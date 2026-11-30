#include "editor/document.hpp"

#include "core/utf8.hpp"
#include "editor/syntax.hpp"

#include <algorithm>
#include <atomic>
#include <fstream>
#include <iterator>

namespace alya {

uint64_t Document::next_id() {
    static std::atomic<uint64_t> counter{1};
    return counter.fetch_add(1, std::memory_order_relaxed);
}

namespace {

bool is_word_char(char c) {
    unsigned char u = static_cast<unsigned char>(c);
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') ||
           (u >= '0' && u <= '9') || u == '_' || u >= 0x80;
}

std::string normalize_newlines_in(std::string_view raw, bool& out_crlf) {
    out_crlf = false;
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\r') {
            if (i + 1 < raw.size() && raw[i + 1] == '\n') {
                out_crlf = true;
                out.push_back('\n');
                ++i;
            } else {
                out.push_back('\n');
            }
        } else {
            out.push_back(raw[i]);
        }
    }
    return out;
}

}

bool Document::load_from_file(const std::filesystem::path& file_path) {
    std::ifstream in(file_path, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (raw.size() >= 3 &&
        static_cast<uint8_t>(raw[0]) == 0xEF &&
        static_cast<uint8_t>(raw[1]) == 0xBB &&
        static_cast<uint8_t>(raw[2]) == 0xBF) {
        raw.erase(0, 3);
    }
    std::string normalized = normalize_newlines_in(raw, crlf_);
    buffer_.reset(std::move(normalized));
    path_ = file_path;
    title_ = file_path.filename().string();
    language_ = detect_language(file_path);
    dirty_ = false;
    cursor_ = 0;
    anchor_ = 0;
    preferred_col_ = 0;
    ++version_;
    update_disk_stat();
    return true;
}

void Document::update_disk_stat() {
    if (path_.empty()) {
        has_disk_state_ = false;
        return;
    }
    std::error_code ec;
    auto mt = std::filesystem::last_write_time(path_, ec);
    if (ec) {
        has_disk_state_ = false;
        return;
    }
    auto sz = std::filesystem::file_size(path_, ec);
    if (ec) {
        has_disk_state_ = false;
        return;
    }
    disk_mtime_ = mt;
    disk_size_ = sz;
    has_disk_state_ = true;
}

bool Document::reload_if_changed_externally() {
    if (path_.empty() || !has_disk_state_ || dirty_) {
        return false;
    }
    std::error_code ec;
    auto mt = std::filesystem::last_write_time(path_, ec);
    if (ec) return false;
    auto sz = std::filesystem::file_size(path_, ec);
    if (ec) return false;
    if (mt == disk_mtime_ && sz == disk_size_) {
        return false;
    }

    std::ifstream in(path_, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (raw.size() >= 3 &&
        static_cast<uint8_t>(raw[0]) == 0xEF &&
        static_cast<uint8_t>(raw[1]) == 0xBB &&
        static_cast<uint8_t>(raw[2]) == 0xBF) {
        raw.erase(0, 3);
    }

    LineCol old_lc = cursor_line_col();
    bool new_crlf = false;
    std::string normalized = normalize_newlines_in(raw, new_crlf);
    if (normalized == buffer_.full_text()) {
        crlf_ = new_crlf;
        disk_mtime_ = mt;
        disk_size_ = sz;
        return false;
    }

    crlf_ = new_crlf;
    buffer_.reset(std::move(normalized));
    size_t max_line = buffer_.line_count() > 0 ? buffer_.line_count() - 1 : 0;
    size_t target_line = std::min(old_lc.line, max_line);
    size_t max_col = buffer_.line_length(target_line);
    size_t target_col = std::min(old_lc.col, max_col);
    cursor_ = line_col_to_offset(target_line, target_col);
    anchor_ = cursor_;
    preferred_col_ = target_col;
    dirty_ = false;
    ++version_;
    disk_mtime_ = mt;
    disk_size_ = sz;
    return true;
}

bool Document::save() {
    if (path_.empty()) {
        return false;
    }
    return save_as(path_);
}

bool Document::save_as(const std::filesystem::path& file_path) {
    std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    std::string content = buffer_.full_text();
    if (crlf_) {
        std::string converted;
        converted.reserve(content.size() + buffer_.line_count());
        for (char c : content) {
            if (c == '\n') {
                converted.push_back('\r');
            }
            converted.push_back(c);
        }
        out.write(converted.data(), static_cast<std::streamsize>(converted.size()));
    } else {
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }
    if (!out.good()) {
        return false;
    }
    path_ = file_path;
    title_ = file_path.filename().string();
    LanguageId detected = detect_language(file_path);
    if (detected != language_) {
        language_ = detected;
        ++version_;
    }
    dirty_ = false;
    update_disk_stat();
    return true;
}

void Document::set_untitled_name(std::string name) {
    title_ = std::move(name);
}

void Document::rename_path(const std::filesystem::path& new_path) {
    path_ = new_path;
    title_ = new_path.filename().string();
    LanguageId detected = detect_language(new_path);
    if (detected != language_) {
        language_ = detected;
        ++version_;
    }
    update_disk_stat();
}

void Document::touch() {
    dirty_ = true;
    ++version_;
}

void Document::clear_selection_if_needed(bool extend_sel) {
    if (!extend_sel) {
        anchor_ = cursor_;
    }
}

void Document::delete_selection(double time_sec) {
    if (!has_selection()) {
        return;
    }
    size_t s = sel_start();
    size_t e = sel_end();
    size_t cb = cursor_;
    size_t ab = anchor_;
    cursor_ = s;
    anchor_ = s;
    buffer_.erase(s, e - s, cb, ab, cursor_, anchor_, time_sec, false);
    touch();
}

void Document::insert_text(std::string_view text, double time_sec) {
    if (text.empty()) {
        return;
    }
    std::string clean;
    clean.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            if (i + 1 < text.size() && text[i + 1] == '\n') {
                ++i;
            }
            clean.push_back('\n');
        } else {
            clean.push_back(text[i]);
        }
    }

    bool coalesce = !has_selection() && clean.size() <= 4 && clean != "\n";
    if (has_selection()) {
        delete_selection(time_sec);
    }
    size_t cb = cursor_;
    size_t ab = anchor_;
    cursor_ += clean.size();
    anchor_ = cursor_;
    buffer_.insert(cb, clean, cb, ab, cursor_, anchor_, time_sec, coalesce);
    preferred_col_ = cursor_line_col().col;
    touch();
}

void Document::insert_newline(int tab_size, double time_sec) {
    if (has_selection()) {
        delete_selection(time_sec);
    }
    LineCol lc = cursor_line_col();
    std::string line = buffer_.line_text(lc.line);
    std::string indent;
    for (char c : line) {
        if (c == ' ' || c == '\t') {
            indent.push_back(c);
        } else {
            break;
        }
    }
    size_t ls = buffer_.line_start(lc.line);
    size_t rel = cursor_ - ls;
    if (rel > 0 && rel <= line.size()) {
        char prev = line[rel - 1];
        if (prev == '{' || prev == ':' || prev == '(' || prev == '[') {
            indent.append(static_cast<size_t>(tab_size), ' ');
        }
    }

    std::string ins = "\n" + indent;
    size_t cb = cursor_;
    size_t ab = anchor_;
    cursor_ += ins.size();
    anchor_ = cursor_;
    buffer_.insert(cb, ins, cb, ab, cursor_, anchor_, time_sec, false);
    preferred_col_ = cursor_line_col().col;
    touch();
}

void Document::backspace(double time_sec) {
    if (has_selection()) {
        delete_selection(time_sec);
        preferred_col_ = cursor_line_col().col;
        return;
    }
    if (cursor_ == 0) {
        return;
    }
    size_t line_idx = buffer_.line_from_offset(cursor_);
    size_t ls = buffer_.line_start(line_idx);
    std::string slice = buffer_.substr(ls, cursor_ - ls);
    size_t prev = ls + utf8::prev_char(slice, slice.size());
    if (cursor_ == ls) {
        prev = cursor_ - 1;
    }
    size_t len = cursor_ - prev;
    size_t cb = cursor_;
    size_t ab = anchor_;
    cursor_ = prev;
    anchor_ = prev;
    buffer_.erase(prev, len, cb, ab, cursor_, anchor_, time_sec, true);
    preferred_col_ = cursor_line_col().col;
    touch();
}

void Document::del_forward(double time_sec) {
    if (has_selection()) {
        delete_selection(time_sec);
        preferred_col_ = cursor_line_col().col;
        return;
    }
    if (cursor_ >= buffer_.size()) {
        return;
    }
    size_t line_idx = buffer_.line_from_offset(cursor_);
    size_t le = buffer_.line_end(line_idx);
    size_t len = 1;
    if (cursor_ < le) {
        std::string tail = buffer_.substr(cursor_, std::min<size_t>(4, le - cursor_));
        len = utf8::next_char(tail, 0);
        if (len == 0) len = 1;
    }
    size_t cb = cursor_;
    size_t ab = anchor_;
    buffer_.erase(cursor_, len, cb, ab, cursor_, anchor_, time_sec, true);
    touch();
}

void Document::indent_or_tab(int tab_size, double time_sec) {
    std::string spaces(static_cast<size_t>(tab_size), ' ');
    if (!has_selection()) {
        insert_text(spaces, time_sec);
        return;
    }
    size_t s = sel_start();
    size_t e = sel_end();
    size_t l0 = buffer_.line_from_offset(s);
    size_t l1 = buffer_.line_from_offset(e > s ? e - 1 : e);
    if (l0 == l1) {
        insert_text(spaces, time_sec);
        return;
    }
    for (size_t l = l1 + 1; l > l0; --l) {
        size_t ls = buffer_.line_start(l - 1);
        buffer_.insert(ls, spaces, cursor_, anchor_, cursor_, anchor_, time_sec, false);
    }
    cursor_ += spaces.size() * (l1 - l0 + 1);
    anchor_ += spaces.size();
    touch();
}

void Document::unindent(int tab_size, double time_sec) {
    size_t s = sel_start();
    size_t e = sel_end();
    size_t l0 = buffer_.line_from_offset(s);
    size_t l1 = buffer_.line_from_offset((e > s) ? (e - 1) : e);
    for (size_t l = l1 + 1; l > l0; --l) {
        size_t idx = l - 1;
        size_t ls = buffer_.line_start(idx);
        std::string line = buffer_.line_text(idx);
        size_t remove_count = 0;
        if (!line.empty() && line[0] == '\t') {
            remove_count = 1;
        } else {
            while (remove_count < static_cast<size_t>(tab_size) &&
                   remove_count < line.size() && line[remove_count] == ' ') {
                ++remove_count;
            }
        }
        if (remove_count > 0) {
            size_t cb = cursor_;
            size_t ab = anchor_;
            if (cursor_ > ls) {
                cursor_ = (cursor_ - ls > remove_count) ? (cursor_ - remove_count) : ls;
            }
            if (anchor_ > ls) {
                anchor_ = (anchor_ - ls > remove_count) ? (anchor_ - remove_count) : ls;
            }
            buffer_.erase(ls, remove_count, cb, ab, cursor_, anchor_, time_sec, false);
            touch();
        }
    }
    preferred_col_ = cursor_line_col().col;
}

void Document::duplicate_line(double time_sec) {
    LineCol lc = cursor_line_col();
    std::string line = buffer_.line_text(lc.line);
    size_t le = buffer_.line_end(lc.line);
    std::string ins = "\n" + line;
    size_t cb = cursor_;
    size_t ab = anchor_;
    cursor_ += ins.size();
    anchor_ = cursor_;
    buffer_.insert(le, ins, cb, ab, cursor_, anchor_, time_sec, false);
    touch();
}

bool Document::undo() {
    size_t c = cursor_;
    size_t a = anchor_;
    if (!buffer_.undo(c, a)) {
        return false;
    }
    cursor_ = std::min(c, buffer_.size());
    anchor_ = std::min(a, buffer_.size());
    preferred_col_ = cursor_line_col().col;
    touch();
    return true;
}

bool Document::redo() {
    size_t c = cursor_;
    size_t a = anchor_;
    if (!buffer_.redo(c, a)) {
        return false;
    }
    cursor_ = std::min(c, buffer_.size());
    anchor_ = std::min(a, buffer_.size());
    preferred_col_ = cursor_line_col().col;
    touch();
    return true;
}

void Document::move_left(bool extend_sel) {
    if (!extend_sel && has_selection()) {
        cursor_ = sel_start();
        anchor_ = cursor_;
        preferred_col_ = cursor_line_col().col;
        return;
    }
    if (cursor_ > 0) {
        size_t line_idx = buffer_.line_from_offset(cursor_);
        size_t ls = buffer_.line_start(line_idx);
        if (cursor_ == ls) {
            --cursor_;
        } else {
            std::string slice = buffer_.substr(ls, cursor_ - ls);
            cursor_ = ls + utf8::prev_char(slice, slice.size());
        }
    }
    clear_selection_if_needed(extend_sel);
    preferred_col_ = cursor_line_col().col;
}

void Document::move_right(bool extend_sel) {
    if (!extend_sel && has_selection()) {
        cursor_ = sel_end();
        anchor_ = cursor_;
        preferred_col_ = cursor_line_col().col;
        return;
    }
    if (cursor_ < buffer_.size()) {
        size_t line_idx = buffer_.line_from_offset(cursor_);
        size_t le = buffer_.line_end(line_idx);
        if (cursor_ >= le) {
            ++cursor_;
        } else {
            std::string tail = buffer_.substr(cursor_, std::min<size_t>(4, le - cursor_));
            size_t step = utf8::next_char(tail, 0);
            cursor_ += (step > 0 ? step : 1);
        }
    }
    clear_selection_if_needed(extend_sel);
    preferred_col_ = cursor_line_col().col;
}

void Document::move_word_left(bool extend_sel) {
    if (cursor_ == 0) {
        clear_selection_if_needed(extend_sel);
        return;
    }
    while (cursor_ > 0 && !is_word_char(buffer_.char_at(cursor_ - 1))) {
        --cursor_;
    }
    while (cursor_ > 0 && is_word_char(buffer_.char_at(cursor_ - 1))) {
        --cursor_;
    }
    clear_selection_if_needed(extend_sel);
    preferred_col_ = cursor_line_col().col;
}

void Document::move_word_right(bool extend_sel) {
    size_t sz = buffer_.size();
    while (cursor_ < sz && !is_word_char(buffer_.char_at(cursor_))) {
        ++cursor_;
    }
    while (cursor_ < sz && is_word_char(buffer_.char_at(cursor_))) {
        ++cursor_;
    }
    clear_selection_if_needed(extend_sel);
    preferred_col_ = cursor_line_col().col;
}

void Document::move_up(bool extend_sel) {
    LineCol lc = cursor_line_col();
    if (lc.line > 0) {
        cursor_ = line_col_to_offset(lc.line - 1, preferred_col_);
    } else {
        cursor_ = 0;
    }
    clear_selection_if_needed(extend_sel);
}

void Document::move_down(bool extend_sel) {
    LineCol lc = cursor_line_col();
    if (lc.line + 1 < buffer_.line_count()) {
        cursor_ = line_col_to_offset(lc.line + 1, preferred_col_);
    } else {
        cursor_ = buffer_.size();
    }
    clear_selection_if_needed(extend_sel);
}

void Document::move_home(bool extend_sel) {
    LineCol lc = cursor_line_col();
    size_t ls = buffer_.line_start(lc.line);
    std::string line = buffer_.line_text(lc.line);
    size_t first_non_ws = 0;
    while (first_non_ws < line.size() && (line[first_non_ws] == ' ' || line[first_non_ws] == '\t')) {
        ++first_non_ws;
    }
    if (cursor_ != ls + first_non_ws && first_non_ws < line.size()) {
        cursor_ = ls + first_non_ws;
    } else {
        cursor_ = ls;
    }
    clear_selection_if_needed(extend_sel);
    preferred_col_ = cursor_line_col().col;
}

void Document::move_end(bool extend_sel) {
    LineCol lc = cursor_line_col();
    cursor_ = buffer_.line_end(lc.line);
    clear_selection_if_needed(extend_sel);
    preferred_col_ = cursor_line_col().col;
}

void Document::move_doc_start(bool extend_sel) {
    cursor_ = 0;
    clear_selection_if_needed(extend_sel);
    preferred_col_ = 0;
}

void Document::move_doc_end(bool extend_sel) {
    cursor_ = buffer_.size();
    clear_selection_if_needed(extend_sel);
    preferred_col_ = cursor_line_col().col;
}

void Document::select_all() {
    anchor_ = 0;
    cursor_ = buffer_.size();
    preferred_col_ = cursor_line_col().col;
}

void Document::set_cursor(size_t offset, bool extend_sel) {
    cursor_ = std::min(offset, buffer_.size());
    clear_selection_if_needed(extend_sel);
    preferred_col_ = cursor_line_col().col;
}

std::string Document::selected_text() const {
    if (!has_selection()) {
        return {};
    }
    size_t s = sel_start();
    size_t e = sel_end();
    return buffer_.substr(s, e - s);
}

bool Document::find_next(std::string_view query, bool wrap) {
    if (query.empty()) {
        return false;
    }
    std::string full = buffer_.full_text();
    size_t start_pos = std::min(sel_end(), full.size());
    size_t found = full.find(query, start_pos);
    if (found == std::string::npos && wrap) {
        found = full.find(query, 0);
    }
    if (found == std::string::npos) {
        return false;
    }
    anchor_ = found;
    cursor_ = found + query.size();
    preferred_col_ = cursor_line_col().col;
    return true;
}

LineCol Document::offset_to_line_col(size_t offset) const {
    offset = std::min(offset, buffer_.size());
    size_t line = buffer_.line_from_offset(offset);
    size_t ls = buffer_.line_start(line);
    std::string prefix = buffer_.substr(ls, offset - ls);
    return LineCol{line, utf8::count_codepoints(prefix)};
}

LineCol Document::cursor_line_col() const {
    return offset_to_line_col(cursor_);
}

size_t Document::line_col_to_offset(size_t line, size_t col) const {
    if (line >= buffer_.line_count()) {
        return buffer_.size();
    }
    size_t ls = buffer_.line_start(line);
    std::string text = buffer_.line_text(line);
    size_t byte_off = 0;
    size_t cp = 0;
    while (byte_off < text.size() && cp < col) {
        byte_off = utf8::next_char(text, byte_off);
        ++cp;
    }
    return ls + byte_off;
}

}
