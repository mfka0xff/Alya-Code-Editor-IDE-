#include "editor/piece_table.hpp"

#include <algorithm>
#include <cstring>

namespace alya {

PieceTable::PieceTable(std::string initial_text) {
    reset(std::move(initial_text));
}

void PieceTable::reset(std::string initial_text) {
    original_ = std::move(initial_text);
    add_.clear();
    pieces_.clear();
    total_size_ = original_.size();
    if (total_size_ > 0) {
        pieces_.push_back(Piece{BufferSource::Original, 0, total_size_});
    }
    undo_stack_.clear();
    redo_stack_.clear();
    rebuild_line_index();
}

void PieceTable::normalize_pieces() {
    std::vector<Piece> merged;
    merged.reserve(pieces_.size());
    for (const auto& p : pieces_) {
        if (p.length == 0) {
            continue;
        }
        if (!merged.empty() && merged.back().source == p.source &&
            merged.back().offset + merged.back().length == p.offset) {
            merged.back().length += p.length;
        } else {
            merged.push_back(p);
        }
    }
    pieces_ = std::move(merged);
}

void PieceTable::insert_raw(size_t pos, std::string_view text) {
    if (text.empty()) {
        return;
    }
    pos = std::min(pos, total_size_);
    size_t add_offset = add_.size();
    add_.append(text);
    Piece new_piece{BufferSource::Add, add_offset, text.size()};

    if (pieces_.empty()) {
        pieces_.push_back(new_piece);
        total_size_ += text.size();
        rebuild_line_index();
        return;
    }

    std::vector<Piece> next;
    next.reserve(pieces_.size() + 2);
    size_t cursor = 0;
    bool inserted = false;

    for (const auto& p : pieces_) {
        if (!inserted && pos == cursor) {
            next.push_back(new_piece);
            inserted = true;
        }
        if (!inserted && pos > cursor && pos < cursor + p.length) {
            size_t left_len = pos - cursor;
            next.push_back(Piece{p.source, p.offset, left_len});
            next.push_back(new_piece);
            next.push_back(Piece{p.source, p.offset + left_len, p.length - left_len});
            inserted = true;
        } else {
            next.push_back(p);
        }
        cursor += p.length;
    }
    if (!inserted) {
        next.push_back(new_piece);
    }

    pieces_ = std::move(next);
    normalize_pieces();
    total_size_ += text.size();
    rebuild_line_index();
}

void PieceTable::erase_raw(size_t pos, size_t len) {
    if (len == 0 || pos >= total_size_) {
        return;
    }
    size_t end_pos = std::min(total_size_, pos + len);
    size_t actual_len = end_pos - pos;

    std::vector<Piece> next;
    next.reserve(pieces_.size() + 1);
    size_t cursor = 0;

    for (const auto& p : pieces_) {
        size_t p_start = cursor;
        size_t p_end = cursor + p.length;
        if (p_end <= pos || p_start >= end_pos) {
            next.push_back(p);
        } else {
            if (p_start < pos) {
                next.push_back(Piece{p.source, p.offset, pos - p_start});
            }
            if (p_end > end_pos) {
                size_t skip = end_pos - p_start;
                next.push_back(Piece{p.source, p.offset + skip, p_end - end_pos});
            }
        }
        cursor = p_end;
    }

    pieces_ = std::move(next);
    normalize_pieces();
    total_size_ -= actual_len;
    rebuild_line_index();
}

void PieceTable::insert(size_t pos, std::string_view text, size_t cursor_before, size_t anchor_before,
                        size_t cursor_after, size_t anchor_after, double time_sec, bool allow_coalesce) {
    if (text.empty()) {
        return;
    }
    bool coalesce = allow_coalesce && !undo_stack_.empty() &&
                    undo_stack_.back().kind == 1 &&
                    (time_sec - undo_stack_.back().timestamp) < 0.75 &&
                    undo_stack_.back().cursor_after == cursor_before &&
                    text.find('\n') == std::string_view::npos;

    if (!coalesce) {
        UndoEntry entry;
        entry.pieces = pieces_;
        entry.total_size = total_size_;
        entry.cursor_before = cursor_before;
        entry.anchor_before = anchor_before;
        entry.cursor_after = cursor_after;
        entry.anchor_after = anchor_after;
        entry.kind = 1;
        entry.timestamp = time_sec;
        undo_stack_.push_back(std::move(entry));
        if (undo_stack_.size() > 512) {
            undo_stack_.erase(undo_stack_.begin());
        }
    } else {
        undo_stack_.back().cursor_after = cursor_after;
        undo_stack_.back().anchor_after = anchor_after;
        undo_stack_.back().timestamp = time_sec;
    }

    redo_stack_.clear();
    insert_raw(pos, text);
}

void PieceTable::erase(size_t pos, size_t len, size_t cursor_before, size_t anchor_before,
                       size_t cursor_after, size_t anchor_after, double time_sec, bool allow_coalesce) {
    if (len == 0 || pos >= total_size_) {
        return;
    }
    bool coalesce = allow_coalesce && !undo_stack_.empty() &&
                    undo_stack_.back().kind == 2 &&
                    (time_sec - undo_stack_.back().timestamp) < 0.75 &&
                    undo_stack_.back().cursor_after == cursor_before;

    if (!coalesce) {
        UndoEntry entry;
        entry.pieces = pieces_;
        entry.total_size = total_size_;
        entry.cursor_before = cursor_before;
        entry.anchor_before = anchor_before;
        entry.cursor_after = cursor_after;
        entry.anchor_after = anchor_after;
        entry.kind = 2;
        entry.timestamp = time_sec;
        undo_stack_.push_back(std::move(entry));
        if (undo_stack_.size() > 512) {
            undo_stack_.erase(undo_stack_.begin());
        }
    } else {
        undo_stack_.back().cursor_after = cursor_after;
        undo_stack_.back().anchor_after = anchor_after;
        undo_stack_.back().timestamp = time_sec;
    }

    redo_stack_.clear();
    erase_raw(pos, len);
}

bool PieceTable::undo(size_t& out_cursor, size_t& out_anchor) {
    if (undo_stack_.empty()) {
        return false;
    }
    UndoEntry top = std::move(undo_stack_.back());
    undo_stack_.pop_back();

    UndoEntry redo;
    redo.pieces = std::move(pieces_);
    redo.total_size = total_size_;
    redo.cursor_before = top.cursor_before;
    redo.anchor_before = top.anchor_before;
    redo.cursor_after = top.cursor_after;
    redo.anchor_after = top.anchor_after;
    redo_stack_.push_back(std::move(redo));

    pieces_ = std::move(top.pieces);
    total_size_ = top.total_size;
    out_cursor = top.cursor_before;
    out_anchor = top.anchor_before;
    rebuild_line_index();
    return true;
}

bool PieceTable::redo(size_t& out_cursor, size_t& out_anchor) {
    if (redo_stack_.empty()) {
        return false;
    }
    UndoEntry top = std::move(redo_stack_.back());
    redo_stack_.pop_back();

    UndoEntry undo_item;
    undo_item.pieces = std::move(pieces_);
    undo_item.total_size = total_size_;
    undo_item.cursor_before = top.cursor_before;
    undo_item.anchor_before = top.anchor_before;
    undo_item.cursor_after = top.cursor_after;
    undo_item.anchor_after = top.anchor_after;
    undo_stack_.push_back(std::move(undo_item));

    pieces_ = std::move(top.pieces);
    total_size_ = top.total_size;
    out_cursor = top.cursor_after;
    out_anchor = top.anchor_after;
    rebuild_line_index();
    return true;
}

void PieceTable::rebuild_line_index() {
    line_starts_.clear();
    line_starts_.push_back(0);
    size_t offset = 0;
    for (const auto& p : pieces_) {
        const std::string& src = (p.source == BufferSource::Original) ? original_ : add_;
        const char* data = src.data() + p.offset;
        size_t i = 0;
        while (i < p.length) {
            const void* found = std::memchr(data + i, '\n', p.length - i);
            if (!found) {
                break;
            }
            size_t rel = static_cast<const char*>(found) - data;
            line_starts_.push_back(offset + rel + 1);
            i = rel + 1;
        }
        offset += p.length;
    }
}

size_t PieceTable::line_count() const {
    return line_starts_.size();
}

size_t PieceTable::line_start(size_t line_idx) const {
    if (line_idx >= line_starts_.size()) {
        return total_size_;
    }
    return line_starts_[line_idx];
}

size_t PieceTable::line_end(size_t line_idx) const {
    if (line_idx + 1 < line_starts_.size()) {
        size_t next = line_starts_[line_idx + 1];
        return next > 0 ? next - 1 : 0;
    }
    return total_size_;
}

size_t PieceTable::line_length(size_t line_idx) const {
    size_t start = line_start(line_idx);
    size_t end = line_end(line_idx);
    return end >= start ? (end - start) : 0;
}

size_t PieceTable::line_from_offset(size_t offset) const {
    if (line_starts_.empty()) {
        return 0;
    }
    auto it = std::upper_bound(line_starts_.begin(), line_starts_.end(), offset);
    if (it == line_starts_.begin()) {
        return 0;
    }
    return static_cast<size_t>((it - line_starts_.begin()) - 1);
}

std::string PieceTable::substr(size_t pos, size_t len) const {
    if (len == 0 || pos >= total_size_) {
        return {};
    }
    size_t end_pos = std::min(total_size_, pos + len);
    std::string out;
    out.reserve(end_pos - pos);

    size_t cursor = 0;
    for (const auto& p : pieces_) {
        size_t p_start = cursor;
        size_t p_end = cursor + p.length;
        if (p_end > pos && p_start < end_pos) {
            size_t copy_start = std::max(pos, p_start) - p_start;
            size_t copy_end = std::min(end_pos, p_end) - p_start;
            const std::string& src = (p.source == BufferSource::Original) ? original_ : add_;
            out.append(src, p.offset + copy_start, copy_end - copy_start);
        }
        cursor = p_end;
        if (cursor >= end_pos) {
            break;
        }
    }
    return out;
}

std::string PieceTable::line_text(size_t line_idx) const {
    size_t start = line_start(line_idx);
    size_t end = line_end(line_idx);
    return substr(start, end >= start ? (end - start) : 0);
}

std::string PieceTable::full_text() const {
    return substr(0, total_size_);
}

char PieceTable::char_at(size_t pos) const {
    if (pos >= total_size_) {
        return '\0';
    }
    size_t cursor = 0;
    for (const auto& p : pieces_) {
        if (pos < cursor + p.length) {
            const std::string& src = (p.source == BufferSource::Original) ? original_ : add_;
            return src[p.offset + (pos - cursor)];
        }
        cursor += p.length;
    }
    return '\0';
}

}
