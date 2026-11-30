#pragma once

#include "core/anim.hpp"
#include "core/config.hpp"
#include "core/types.hpp"
#include "editor/syntax.hpp"
#include "ui/text_input.hpp"

#include <imgui.h>

namespace alya {

class Document;
class TooltipManager;

struct EditorAction {
    bool request_save = false;
    bool request_save_as = false;
    bool modified = false;
};

class EditorView {
public:
    void open_find(Document* doc, double time_sec);
    void close_find();
    bool find_open() const { return find_open_; }
    bool find_focused() const { return find_focused_; }
    void reset_scroll();

    EditorAction render(ImDrawList* dl, ImFont* mono_font, ImFont* ui_font,
                        Rect bounds, Document* doc, const AppConfig& cfg,
                        float scale, float dt, double time_sec,
                        bool blocked, TooltipManager& tooltips, bool& out_animating);

private:
    float measure_line_prefix(ImFont* font, float font_size, std::string_view line,
                              size_t byte_limit, int tab_size) const;
    size_t x_to_byte_offset(ImFont* font, float font_size, std::string_view line,
                            float local_x, int tab_size) const;
    std::string expand_tabs(std::string_view text, int tab_size) const;
    void ensure_cursor_visible(ImFont* font, float font_size, const Document& doc,
                               Rect text_area, float line_h, int tab_size);
    void handle_keyboard(Document& doc, const AppConfig& cfg, double time_sec,
                         EditorAction& action, bool& caret_moved);

    SyntaxCache syntax_cache_;
    SmoothFloat scroll_x_{};
    SmoothFloat scroll_y_{};
    SmoothFloat caret_x_{};
    SmoothFloat caret_y_{};
    SmoothFloat find_anim_{};
    SmoothFloat scrollbar_alpha_{};
    bool caret_init_ = false;
    bool selecting_ = false;
    bool find_open_ = false;
    bool find_focused_ = false;
    bool find_case_sensitive_ = false;
    bool sb_dragging_ = false;
    float sb_drag_offset_ = 0.0f;
    TextInputState find_input_;
    double last_blink_reset_ = 0.0;
    const Document* last_doc_ = nullptr;
};

}
