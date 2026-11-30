#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace alya {

enum class BufferSource : uint8_t {
    Original,
    Add
};

struct Piece {
    BufferSource source = BufferSource::Original;
    size_t offset = 0;
    size_t length = 0;
};

struct UndoEntry {
    std::vector<Piece> pieces;
    size_t total_size = 0;
    size_t cursor_before = 0;
    size_t anchor_before = 0;
    size_t cursor_after = 0;
    size_t anchor_after = 0;
    uint8_t kind = 0;
    double timestamp = 0.0;
};

class PieceTable {
public:
    PieceTable() = default;
    explicit PieceTable(std::string initial_text);

    void reset(std::string initial_text);

    void insert(size_t pos, std::string_view text, size_t cursor_before, size_t anchor_before,
                size_t cursor_after, size_t anchor_after, double time_sec, bool allow_coalesce);
    void erase(size_t pos, size_t len, size_t cursor_before, size_t anchor_before,
               size_t cursor_after, size_t anchor_after, double time_sec, bool allow_coalesce);

    bool can_undo() const { return !undo_stack_.empty(); }
    bool can_redo() const { return !redo_stack_.empty(); }
    bool undo(size_t& out_cursor, size_t& out_anchor);
    bool redo(size_t& out_cursor, size_t& out_anchor);

    size_t size() const { return total_size_; }
    size_t line_count() const;
    size_t line_start(size_t line_idx) const;
    size_t line_end(size_t line_idx) const;
    size_t line_length(size_t line_idx) const;
    size_t line_from_offset(size_t offset) const;

    std::string line_text(size_t line_idx) const;
    std::string substr(size_t pos, size_t len) const;
    std::string full_text() const;
    char char_at(size_t pos) const;

private:
    void rebuild_line_index();
    void insert_raw(size_t pos, std::string_view text);
    void erase_raw(size_t pos, size_t len);
    void normalize_pieces();

    std::string original_;
    std::string add_;
    std::vector<Piece> pieces_;
    size_t total_size_ = 0;
    std::vector<size_t> line_starts_{0};
    std::vector<UndoEntry> undo_stack_;
    std::vector<UndoEntry> redo_stack_;
};

}
