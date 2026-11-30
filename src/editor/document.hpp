#pragma once

#include "editor/piece_table.hpp"
#include "theme/theme.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace alya {

struct LineCol {
    size_t line = 0;
    size_t col = 0;
};

class Document {
public:
    Document() = default;

    bool load_from_file(const std::filesystem::path& file_path);
    bool reload_if_changed_externally();
    void rename_path(const std::filesystem::path& new_path);
    bool save();
    bool save_as(const std::filesystem::path& file_path);

    void insert_text(std::string_view text, double time_sec);
    void insert_newline(int tab_size, double time_sec);
    void backspace(double time_sec);
    void del_forward(double time_sec);
    void indent_or_tab(int tab_size, double time_sec);
    void unindent(int tab_size, double time_sec);
    void duplicate_line(double time_sec);

    bool undo();
    bool redo();

    void move_left(bool extend_sel);
    void move_right(bool extend_sel);
    void move_word_left(bool extend_sel);
    void move_word_right(bool extend_sel);
    void move_up(bool extend_sel);
    void move_down(bool extend_sel);
    void move_home(bool extend_sel);
    void move_end(bool extend_sel);
    void move_doc_start(bool extend_sel);
    void move_doc_end(bool extend_sel);
    void select_all();
    void set_cursor(size_t offset, bool extend_sel);

    bool has_selection() const { return cursor_ != anchor_; }
    size_t sel_start() const { return cursor_ < anchor_ ? cursor_ : anchor_; }
    size_t sel_end() const { return cursor_ > anchor_ ? cursor_ : anchor_; }
    std::string selected_text() const;
    void delete_selection(double time_sec);

    bool find_next(std::string_view query, bool wrap = true);

    LineCol cursor_line_col() const;
    LineCol offset_to_line_col(size_t offset) const;
    size_t line_col_to_offset(size_t line, size_t col) const;

    const PieceTable& buffer() const { return buffer_; }
    const std::filesystem::path& path() const { return path_; }
    const std::string& title() const { return title_; }
    LanguageId language() const { return language_; }
    void set_language(LanguageId lang) { language_ = lang; ++version_; }
    bool dirty() const { return dirty_; }
    bool crlf() const { return crlf_; }
    size_t cursor() const { return cursor_; }
    size_t anchor() const { return anchor_; }
    uint64_t version() const { return version_; }
    uint64_t id() const { return id_; }

    void set_untitled_name(std::string name);

private:
    static uint64_t next_id();
    uint64_t id_ = next_id();
    void update_disk_stat();
    void clear_selection_if_needed(bool extend_sel);
    void touch();

    PieceTable buffer_;
    std::filesystem::path path_;
    std::string title_ = "untitled";
    LanguageId language_ = LanguageId::Plain;
    std::filesystem::file_time_type disk_mtime_{};
    uintmax_t disk_size_ = 0;
    bool has_disk_state_ = false;
    bool dirty_ = false;
    bool crlf_ = false;
    size_t cursor_ = 0;
    size_t anchor_ = 0;
    size_t preferred_col_ = 0;
    uint64_t version_ = 1;
};

}
