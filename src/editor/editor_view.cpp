#include "editor/editor_view.hpp"

#include "core/utf8.hpp"
#include "editor/document.hpp"
#include "ui/draw.hpp"
#include "ui/tooltip.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace alya {

namespace {

std::vector<size_t> find_all_matches(const std::string& haystack, const std::string& needle, bool case_sensitive) {
    std::vector<size_t> out;
    if (needle.empty() || haystack.size() < needle.size()) return out;
    if (case_sensitive) {
        size_t pos = 0;
        while ((pos = haystack.find(needle, pos)) != std::string::npos) {
            out.push_back(pos);
            pos += needle.size();
            if (out.size() >= 10000) break;
        }
    } else {
        auto lower_eq = [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        };
        size_t limit = haystack.size() - needle.size();
        for (size_t i = 0; i <= limit;) {
            bool match = true;
            for (size_t j = 0; j < needle.size(); ++j) {
                if (!lower_eq(haystack[i + j], needle[j])) {
                    match = false;
                    break;
                }
            }
            if (match) {
                out.push_back(i);
                i += needle.size();
                if (out.size() >= 10000) break;
            } else {
                ++i;
            }
        }
    }
    return out;
}

char matching_closer(char open, LanguageId lang) {
    if (lang == LanguageId::Plain || lang == LanguageId::Markdown) {
        if (open == '(') return ')';
        if (open == '[') return ']';
        if (open == '{') return '}';
        if (open == '"') return '"';
        return '\0';
    }
    switch (open) {
        case '(': return ')';
        case '[': return ']';
        case '{': return '}';
        case '"': return '"';
        case '\'': return (lang == LanguageId::Rust || lang == LanguageId::Markdown) ? '\0' : '\'';
        case '`':
            if (lang == LanguageId::JavaScript || lang == LanguageId::TypeScript ||
                lang == LanguageId::Go || lang == LanguageId::Shell ||
                lang == LanguageId::PowerShell || lang == LanguageId::Sql ||
                lang == LanguageId::Php || lang == LanguageId::Ruby ||
                lang == LanguageId::Perl || lang == LanguageId::Python) {
                return '`';
            }
            return '\0';
        default: return '\0';
    }
}

bool is_closing_delimiter(char ch) {
    return ch == ')' || ch == ']' || ch == '}' || ch == '"' || ch == '\'' || ch == '`';
}

bool is_pair_match(char left, char right) {
    return (left == '(' && right == ')') ||
           (left == '[' && right == ']') ||
           (left == '{' && right == '}') ||
           (left == '"' && right == '"') ||
           (left == '\'' && right == '\'') ||
           (left == '`' && right == '`');
}

bool can_auto_close_context(const Document& doc, char open, char prev, char next) {
    if (next != '\0' && next != '\n' && next != ' ' && next != '\t' &&
        next != ')' && next != ']' && next != '}' && next != ',' && next != ';' && next != ':') {
        return false;
    }
    if (open == '"' || open == '\'' || open == '`') {
        auto is_alnum = [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        };
        if (prev == '\\' || prev == open || is_alnum(prev)) return false;
        if (open == '\'' && (doc.language() == LanguageId::Rust) && (prev == '&' || prev == '<')) return false;
    }
    return true;
}

std::string line_leading_ws(const std::string& line) {
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    return line.substr(0, i);
}

bool should_indent_after_enter(const Document& doc, size_t cursor_off) {
    if (cursor_off == 0) return false;
    char prev = doc.buffer().char_at(cursor_off - 1);
    if (prev == '{' || prev == '(' || prev == '[') return true;
    if (prev == ':' && (doc.language() == LanguageId::Python || doc.language() == LanguageId::Yaml)) return true;
    return false;
}

}

void EditorView::open_find(Document* doc, double time_sec) {
    find_open_ = true;
    find_focused_ = true;
    if (doc && doc->has_selection()) {
        std::string sel = doc->selected_text();
        if (!sel.empty() && sel.find('\n') == std::string::npos && sel.size() < 128) {
            find_input_.set(std::move(sel), time_sec);
            return;
        }
    }
    find_input_.last_edit_time = time_sec;
}

void EditorView::close_find() {
    find_open_ = false;
    find_focused_ = false;
}

void EditorView::reset_scroll() {
    scroll_x_.snap(0.0f);
    scroll_y_.snap(0.0f);
    caret_init_ = false;
}

std::string EditorView::expand_tabs(std::string_view text, int tab_size) const {
    std::string out;
    out.reserve(text.size());
    size_t col = 0;
    for (size_t i = 0; i < text.size();) {
        if (text[i] == '\t') {
            size_t spaces = static_cast<size_t>(tab_size) - (col % static_cast<size_t>(tab_size));
            out.append(spaces, ' ');
            col += spaces;
            ++i;
        } else {
            size_t next = utf8::next_char(text, i);
            out.append(text.substr(i, next - i));
            ++col;
            i = next;
        }
    }
    return out;
}

float EditorView::measure_line_prefix(ImFont* font, float font_size, std::string_view line,
                                      size_t byte_limit, int tab_size) const {
    byte_limit = std::min(byte_limit, line.size());
    std::string expanded = expand_tabs(line.substr(0, byte_limit), tab_size);
    return draw::measure_text(font, font_size, expanded).x;
}

size_t EditorView::x_to_byte_offset(ImFont* font, float font_size, std::string_view line,
                                    float local_x, int tab_size) const {
    if (local_x <= 0.0f || line.empty()) {
        return 0;
    }
    float prev_x = 0.0f;
    size_t byte_pos = 0;
    size_t col = 0;
    float space_w = draw::measure_text(font, font_size, " ").x;

    while (byte_pos < line.size()) {
        size_t next = (line[byte_pos] == '\t') ? (byte_pos + 1) : utf8::next_char(line, byte_pos);
        float adv = 0.0f;
        if (line[byte_pos] == '\t') {
            size_t spaces = static_cast<size_t>(tab_size) - (col % static_cast<size_t>(tab_size));
            adv = static_cast<float>(spaces) * space_w;
            col += spaces;
        } else {
            adv = draw::measure_text(font, font_size, line.substr(byte_pos, next - byte_pos)).x;
            ++col;
        }
        if (local_x < prev_x + adv * 0.5f) {
            return byte_pos;
        }
        prev_x += adv;
        byte_pos = next;
    }
    return line.size();
}

void EditorView::ensure_cursor_visible(ImFont* font, float font_size, const Document& doc,
                                       Rect text_area, float line_h, int tab_size) {
    LineCol lc = doc.cursor_line_col();
    float cy = static_cast<float>(lc.line) * line_h;
    float margin_y = line_h * 1.5f;
    if (cy < scroll_y_.target + margin_y) {
        scroll_y_.target = std::max(0.0f, cy - margin_y);
    } else if (cy + line_h > scroll_y_.target + text_area.h - margin_y) {
        scroll_y_.target = std::max(0.0f, cy + line_h - text_area.h + margin_y);
    }

    size_t ls = doc.buffer().line_start(lc.line);
    std::string line = doc.buffer().line_text(lc.line);
    size_t rel = std::min(doc.cursor() - ls, line.size());
    float cx = measure_line_prefix(font, font_size, line, rel, tab_size);
    float margin_x = 40.0f;
    if (cx < scroll_x_.target + margin_x) {
        scroll_x_.target = std::max(0.0f, cx - margin_x);
    } else if (cx > scroll_x_.target + text_area.w - margin_x) {
        scroll_x_.target = std::max(0.0f, cx - text_area.w + margin_x);
    }
}

void EditorView::handle_keyboard(Document& doc, const AppConfig& cfg, double time_sec,
                                 EditorAction& action, bool& caret_moved) {
    ImGuiIO& io = ImGui::GetIO();
    bool right_alt = ImGui::IsKeyDown(ImGuiKey_RightAlt);
    bool ctrl = io.KeyCtrl && !io.KeyAlt && !right_alt;
    bool pure_left_alt = io.KeyAlt && !io.KeyCtrl && !right_alt;
    bool shift = io.KeyShift;

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
        if (shift || doc.path().empty()) action.request_save_as = true;
        else action.request_save = true;
        return;
    }

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_A, false)) {
        doc.select_all();
        caret_moved = true;
        return;
    }

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z, true)) {
        if (shift ? doc.redo() : doc.undo()) {
            action.modified = true;
            caret_moved = true;
        }
        return;
    }

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Y, true)) {
        if (doc.redo()) {
            action.modified = true;
            caret_moved = true;
        }
        return;
    }

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_C, false)) {
        std::string sel = doc.selected_text();
        if (!sel.empty()) ImGui::SetClipboardText(sel.c_str());
        return;
    }

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_X, false)) {
        std::string sel = doc.selected_text();
        if (!sel.empty()) {
            ImGui::SetClipboardText(sel.c_str());
            doc.delete_selection(time_sec);
            action.modified = true;
            caret_moved = true;
        }
        return;
    }

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_V, true)) {
        const char* clip = ImGui::GetClipboardText();
        if (clip && *clip) {
            doc.insert_text(clip, time_sec);
            action.modified = true;
            caret_moved = true;
        }
        return;
    }

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_D, true)) {
        doc.duplicate_line(time_sec);
        action.modified = true;
        caret_moved = true;
        return;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true)) {
        if (ctrl) doc.move_word_left(shift);
        else doc.move_left(shift);
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, true)) {
        if (ctrl) doc.move_word_right(shift);
        else doc.move_right(shift);
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, true)) {
        doc.move_up(shift);
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, true)) {
        doc.move_down(shift);
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Home, true)) {
        if (ctrl) doc.move_doc_start(shift);
        else doc.move_home(shift);
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_End, true)) {
        if (ctrl) doc.move_doc_end(shift);
        else doc.move_end(shift);
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_PageUp, true)) {
        for (int i = 0; i < 20; ++i) doc.move_up(shift);
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_PageDown, true)) {
        for (int i = 0; i < 20; ++i) doc.move_down(shift);
        caret_moved = true;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_Backspace, true)) {
        if (cfg.auto_close_pairs && !doc.has_selection() && doc.cursor() > 0 && doc.cursor() < doc.buffer().size()) {
            char left_c = doc.buffer().char_at(doc.cursor() - 1);
            char right_c = doc.buffer().char_at(doc.cursor());
            if (is_pair_match(left_c, right_c)) {
                doc.del_forward(time_sec);
            }
        }
        doc.backspace(time_sec);
        action.modified = true;
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, true)) {
        doc.del_forward(time_sec);
        action.modified = true;
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, true) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, true)) {
        if (cfg.auto_indent && !doc.has_selection()) {
            size_t cur = doc.cursor();
            char left_c = cur > 0 ? doc.buffer().char_at(cur - 1) : '\0';
            char right_c = cur < doc.buffer().size() ? doc.buffer().char_at(cur) : '\0';
            if ((left_c == '{' && right_c == '}') ||
                (left_c == '[' && right_c == ']') ||
                (left_c == '(' && right_c == ')')) {
                LineCol lc = doc.cursor_line_col();
                std::string indent = line_leading_ws(doc.buffer().line_text(lc.line));
                std::string step(static_cast<size_t>(cfg.tab_size), ' ');
                std::string block = "\n" + indent + step + "\n" + indent;
                size_t inner_cursor = cur + 1 + indent.size() + step.size();
                doc.insert_text(block, time_sec);
                doc.set_cursor(inner_cursor, false);
            } else if (should_indent_after_enter(doc, cur)) {
                LineCol lc = doc.cursor_line_col();
                std::string indent = line_leading_ws(doc.buffer().line_text(lc.line));
                std::string step(static_cast<size_t>(cfg.tab_size), ' ');
                doc.insert_text("\n" + indent + step, time_sec);
            } else {
                doc.insert_newline(cfg.tab_size, time_sec);
            }
        } else if (cfg.auto_indent) {
            doc.insert_newline(cfg.tab_size, time_sec);
        } else {
            doc.insert_text("\n", time_sec);
        }
        action.modified = true;
        caret_moved = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Tab, true)) {
        if (shift) doc.unindent(cfg.tab_size, time_sec);
        else doc.indent_or_tab(cfg.tab_size, time_sec);
        action.modified = true;
        caret_moved = true;
    }

    if (!ctrl && !pure_left_alt && !io.InputQueueCharacters.empty()) {
        std::string typed;
        for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
            ImWchar ch = io.InputQueueCharacters[i];
            if (ch >= 32 && ch != 127) {
                typed += utf8::encode_codepoint(static_cast<uint32_t>(ch));
            }
        }
        if (!typed.empty()) {
            bool handled = false;
            if (cfg.auto_close_pairs && typed.size() == 1) {
                char c = typed[0];
                char closer = matching_closer(c, doc.language());
                if (doc.has_selection() && closer != '\0') {
                    std::string sel = doc.selected_text();
                    size_t s = doc.sel_start();
                    std::string wrapped;
                    wrapped.reserve(sel.size() + 2);
                    wrapped.push_back(c);
                    wrapped += sel;
                    wrapped.push_back(closer);
                    doc.insert_text(wrapped, time_sec);
                    doc.set_cursor(s + 1, false);
                    doc.set_cursor(s + 1 + sel.size(), true);
                    handled = true;
                } else if (!doc.has_selection()) {
                    char next_c = doc.buffer().char_at(doc.cursor());
                    char prev_c = doc.cursor() > 0 ? doc.buffer().char_at(doc.cursor() - 1) : '\0';
                    if (is_closing_delimiter(c) && next_c == c &&
                        !(c == closer && can_auto_close_context(doc, c, prev_c, next_c))) {
                        doc.move_right(false);
                        handled = true;
                    } else if (closer != '\0' && can_auto_close_context(doc, c, prev_c, next_c)) {
                        char pair[3] = {c, closer, '\0'};
                        doc.insert_text(pair, time_sec);
                        doc.move_left(false);
                        handled = true;
                    }
                }
            }
            if (!handled) {
                doc.insert_text(typed, time_sec);
            }
            action.modified = true;
            caret_moved = true;
        }
    }
}

EditorAction EditorView::render(ImDrawList* dl, ImFont* mono_font, ImFont* ui_font,
                                Rect bounds, Document* doc, const AppConfig& cfg,
                                float scale, float dt, double time_sec,
                                bool blocked, TooltipManager& tooltips, bool& out_animating) {
    EditorAction action{};
    const UiTheme& u = cfg.theme.ui;
    const bool anim_on = cfg.animations_enabled;

    draw::fill_rect(dl, bounds, u.bg_editor);

    if (!doc) {
        std::string_view title = "Alya";
        std::string_view sub = "Ctrl+O Open File    Ctrl+P Quick Open    Ctrl+N New File";
        float ui_sz = ui_font->FontSize;
        Vec2 tsz = draw::measure_text(ui_font, ui_sz * 1.6f, title);
        Vec2 ssz = draw::measure_text(ui_font, ui_sz, sub);
        float cx = bounds.x + bounds.w * 0.5f;
        float cy = bounds.y + bounds.h * 0.5f;
        draw::text(dl, ui_font, ui_sz * 1.6f, cx - tsz.x * 0.5f, cy - 26.0f * scale, u.text_primary, title);
        draw::text(dl, ui_font, ui_sz, cx - ssz.x * 0.5f, cy + 16.0f * scale, u.text_muted, sub);
        return action;
    }

    if (last_doc_ != doc) {
        last_doc_ = doc;
        caret_init_ = false;
        last_blink_reset_ = time_sec;
    }

    float native_mono = mono_font->FontSize;
    float line_h = std::ceil(native_mono * cfg.line_height);
    size_t line_cnt = doc->buffer().line_count();

    float gutter_w = 14.0f * scale;
    float char_w = draw::measure_text(mono_font, native_mono, "0").x;
    if (cfg.show_line_numbers) {
        int digits = 1;
        for (size_t tmp = line_cnt; tmp >= 10; tmp /= 10) ++digits;
        digits = std::max(digits, 3);
        gutter_w = static_cast<float>(digits) * char_w + 28.0f * scale;
    }

    Rect gutter_rect{bounds.x, bounds.y, gutter_w, bounds.h};
    Rect text_area{bounds.x + gutter_w, bounds.y, std::max(40.0f, bounds.w - gutter_w), bounds.h};
    float pad_left = 12.0f * scale;
    float pad_top = 8.0f * scale;

    float content_h = static_cast<float>(line_cnt) * line_h + text_area.h * 0.5f;
    float max_scroll_y = std::max(0.0f, content_h - text_area.h);
    float max_scroll_x = 4000.0f * scale;

    find_anim_.target = find_open_ ? 1.0f : 0.0f;
    if (!anim_on) {
        find_anim_.snap(find_anim_.target);
    } else {
        find_anim_.speed = 20.0f * cfg.animation_speed;
        out_animating |= find_anim_.step(dt);
    }

    float sb_w = (max_scroll_y > 1.0f) ? 14.0f * scale : 0.0f;
    Rect sb_bar{text_area.right() - sb_w, text_area.y, sb_w, text_area.h};

    Rect find_rect{
        text_area.right() - sb_w - 414.0f * scale,
        text_area.y + 8.0f * scale - (1.0f - find_anim_.current) * 20.0f * scale,
        400.0f * scale,
        36.0f * scale
    };
    bool mouse_in_find = find_open_ && find_rect.contains(ImGui::GetIO().MousePos.x, ImGui::GetIO().MousePos.y);
    bool mouse_in_sb = (sb_w > 0.0f) && (sb_bar.contains(ImGui::GetIO().MousePos.x, ImGui::GetIO().MousePos.y) || sb_dragging_);

    ImGuiIO& io = ImGui::GetIO();
    if (!blocked && !mouse_in_find) {
        if (bounds.contains(io.MousePos.x, io.MousePos.y) && io.MouseWheel != 0.0f) {
            if (io.KeyShift) {
                scroll_x_.target = std::clamp(scroll_x_.target - io.MouseWheel * 48.0f * scale, 0.0f, max_scroll_x);
            } else {
                scroll_y_.target = std::clamp(scroll_y_.target - io.MouseWheel * line_h * 3.0f, 0.0f, max_scroll_y);
            }
        }
        if (bounds.contains(io.MousePos.x, io.MousePos.y) && io.MouseWheelH != 0.0f) {
            scroll_x_.target = std::clamp(scroll_x_.target - io.MouseWheelH * 48.0f * scale, 0.0f, max_scroll_x);
        }
    }

    if (!blocked && mouse_in_find && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        find_focused_ = true;
    } else if (!blocked && text_area.contains(io.MousePos.x, io.MousePos.y) && !mouse_in_sb && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        find_focused_ = false;
    }

    bool caret_moved = false;
    if (!blocked && (!find_open_ || !find_focused_) && !mouse_in_sb && !mouse_in_find) {
        if (text_area.contains(io.MousePos.x, io.MousePos.y)) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
        }

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && text_area.contains(io.MousePos.x, io.MousePos.y)) {
            float rel_y = io.MousePos.y - (text_area.y + pad_top) + scroll_y_.current;
            float rel_x = io.MousePos.x - (text_area.x + pad_left) + scroll_x_.current;
            size_t clicked_line = static_cast<size_t>(std::max(0.0f, std::floor(rel_y / line_h)));
            clicked_line = std::min(clicked_line, line_cnt - 1);
            std::string ltext = doc->buffer().line_text(clicked_line);
            size_t boff = x_to_byte_offset(mono_font, native_mono, ltext, rel_x, cfg.tab_size);
            size_t offset = doc->buffer().line_start(clicked_line) + boff;
            doc->set_cursor(offset, io.KeyShift);
            selecting_ = true;
            caret_moved = true;

            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                size_t ls = doc->buffer().line_start(clicked_line);
                size_t s = boff;
                size_t e = boff;
                auto is_w = [](char c) {
                    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                           (c >= '0' && c <= '9') || c == '_';
                };
                while (s > 0 && is_w(ltext[s - 1])) --s;
                while (e < ltext.size() && is_w(ltext[e])) ++e;
                doc->set_cursor(ls + s, false);
                doc->set_cursor(ls + e, true);
                selecting_ = false;
            }
        } else if (selecting_) {
            if (io.MouseDown[0]) {
                float rel_y = io.MousePos.y - (text_area.y + pad_top) + scroll_y_.current;
                float rel_x = io.MousePos.x - (text_area.x + pad_left) + scroll_x_.current;
                size_t hover_line = static_cast<size_t>(std::max(0.0f, std::floor(rel_y / line_h)));
                hover_line = std::min(hover_line, line_cnt - 1);
                std::string ltext = doc->buffer().line_text(hover_line);
                size_t boff = x_to_byte_offset(mono_font, native_mono, ltext, rel_x, cfg.tab_size);
                doc->set_cursor(doc->buffer().line_start(hover_line) + boff, true);
                caret_moved = true;
            } else {
                selecting_ = false;
            }
        }

        handle_keyboard(*doc, cfg, time_sec, action, caret_moved);
    }

    if (caret_moved) {
        last_blink_reset_ = time_sec;
        ensure_cursor_visible(mono_font, native_mono, *doc, text_area, line_h, cfg.tab_size);
    }

    scroll_y_.target = std::clamp(scroll_y_.target, 0.0f, max_scroll_y);
    scroll_x_.target = std::clamp(scroll_x_.target, 0.0f, max_scroll_x);
    if (!anim_on || !cfg.smooth_scroll) {
        scroll_y_.snap(scroll_y_.target);
        scroll_x_.snap(scroll_x_.target);
    } else {
        scroll_y_.speed = 22.0f * cfg.animation_speed;
        scroll_x_.speed = 22.0f * cfg.animation_speed;
        out_animating |= scroll_y_.step(dt);
        out_animating |= scroll_x_.step(dt);
    }

    size_t first_visible = static_cast<size_t>(std::max(0.0f, std::floor((scroll_y_.current - pad_top) / line_h)));
    size_t last_visible = static_cast<size_t>(std::ceil((scroll_y_.current + text_area.h) / line_h)) + 1;
    first_visible = std::min(first_visible, line_cnt - 1);
    last_visible = std::min(last_visible, line_cnt - 1);

    syntax_cache_.sync(*doc, last_visible);
    const SyntaxColors& palette = cfg.theme.syntax_for(doc->language());
    LineCol cursor_lc = doc->cursor_line_col();

    draw::fill_rect(dl, gutter_rect, u.bg_editor);
    if (cfg.show_line_numbers) {
        draw::line(dl, gutter_rect.right() - 1.0f, gutter_rect.y, gutter_rect.right() - 1.0f, gutter_rect.bottom(),
                   u.border.with_alpha(120), 1.0f);
    }

    dl->PushClipRect(ImVec2(bounds.x, bounds.y), ImVec2(bounds.right(), bounds.bottom()), true);

    bool has_sel = doc->has_selection();
    size_t sel_s = doc->sel_start();
    size_t sel_e = doc->sel_end();

    for (size_t li = first_visible; li <= last_visible; ++li) {
        float ly = text_area.y + pad_top + static_cast<float>(li) * line_h - scroll_y_.current;
        if (ly + line_h < bounds.y || ly > bounds.bottom()) continue;

        if (cfg.highlight_active_line && li == cursor_lc.line && !has_sel) {
            draw::fill_rect(dl, Rect{text_area.x, ly, text_area.w, line_h}, u.line_highlight);
        }

        if (cfg.show_line_numbers) {
            char num_buf[24]{};
            std::snprintf(num_buf, sizeof(num_buf), "%zu", li + 1);
            Vec2 nsz = draw::measure_text(mono_font, native_mono, num_buf);
            Color nc = (li == cursor_lc.line) ? u.gutter_active : u.gutter_text;
            draw::text(dl, mono_font, native_mono,
                       gutter_rect.right() - nsz.x - 12.0f * scale,
                       ly + (line_h - nsz.y) * 0.5f, nc, num_buf);
        }
    }

    std::vector<size_t> find_matches;
    int active_match_idx = -1;
    if (find_open_ && !find_input_.text.empty()) {
        std::string full_text = doc->buffer().full_text();
        find_matches = find_all_matches(full_text, find_input_.text, find_case_sensitive_);
        size_t s0 = doc->sel_start();
        size_t s1 = doc->sel_end();
        for (size_t mi = 0; mi < find_matches.size(); ++mi) {
            if (find_matches[mi] == s0 && s1 - s0 == find_input_.text.size()) {
                active_match_idx = static_cast<int>(mi);
                break;
            }
        }
        if (active_match_idx < 0 && !find_matches.empty()) {
            size_t cur_off = doc->cursor();
            for (size_t mi = 0; mi < find_matches.size(); ++mi) {
                if (find_matches[mi] >= cur_off) {
                    active_match_idx = static_cast<int>(mi);
                    break;
                }
            }
            if (active_match_idx < 0) active_match_idx = 0;
        }
    }

    dl->PushClipRect(ImVec2(text_area.x, text_area.y), ImVec2(text_area.right(), text_area.bottom()), true);

    for (size_t li = first_visible; li <= last_visible; ++li) {
        float ly = text_area.y + pad_top + static_cast<float>(li) * line_h - scroll_y_.current;
        if (ly + line_h < text_area.y || ly > text_area.bottom()) continue;

        size_t ls = doc->buffer().line_start(li);
        size_t le = doc->buffer().line_end(li);
        std::string line_str = doc->buffer().line_text(li);
        float text_y = ly + (line_h - native_mono) * 0.5f;
        float base_x = text_area.x + pad_left - scroll_x_.current;

        if (!find_matches.empty()) {
            size_t qlen = find_input_.text.size();
            auto it = std::lower_bound(find_matches.begin(), find_matches.end(), ls);
            for (; it != find_matches.end() && *it < le; ++it) {
                size_t m_off = *it;
                size_t m_idx = static_cast<size_t>(it - find_matches.begin());
                size_t s_rel = m_off - ls;
                size_t e_rel = std::min(line_str.size(), s_rel + qlen);
                float mx0 = base_x + measure_line_prefix(mono_font, native_mono, line_str, s_rel, cfg.tab_size);
                float mx1 = base_x + measure_line_prefix(mono_font, native_mono, line_str, e_rel, cfg.tab_size);
                if (mx1 > mx0) {
                    bool is_cur = static_cast<int>(m_idx) == active_match_idx;
                    Rect mr{mx0, ly + 1.0f, mx1 - mx0, line_h - 2.0f};
                    draw::fill_rounded_rect(dl, mr, u.accent.with_alpha(is_cur ? 130 : 55), 2.0f);
                    draw::stroke_rounded_rect(dl, mr, u.accent.with_alpha(is_cur ? 220 : 110), 2.0f, 1.0f);
                }
            }
        }

        if (has_sel && sel_e > ls && sel_s <= le) {
            size_t s_rel = (sel_s > ls) ? (sel_s - ls) : 0;
            size_t e_rel = (sel_e < le) ? (sel_e - ls) : line_str.size();
            float sx0 = base_x + measure_line_prefix(mono_font, native_mono, line_str, s_rel, cfg.tab_size);
            float sx1 = base_x + measure_line_prefix(mono_font, native_mono, line_str, e_rel, cfg.tab_size);
            if (sel_e > le) sx1 += char_w * 0.65f;
            if (sx1 > sx0) {
                draw::fill_rect(dl, Rect{sx0, ly, sx1 - sx0, line_h}, u.selection);
            }
        }

        const auto& spans = syntax_cache_.line_tokens(li);
        if (spans.empty() && !line_str.empty()) {
            std::string expanded = expand_tabs(line_str, cfg.tab_size);
            draw::text(dl, mono_font, native_mono, base_x, text_y, palette.plain, expanded);
        } else {
            float cur_x = base_x;
            size_t covered = 0;
            for (const auto& sp : spans) {
                if (sp.start >= line_str.size()) break;
                if (sp.start > covered) {
                    std::string_view gap(line_str.data() + covered, sp.start - covered);
                    std::string expanded_gap = expand_tabs(gap, cfg.tab_size);
                    draw::text(dl, mono_font, native_mono, cur_x, text_y, palette.plain, expanded_gap);
                    cur_x += draw::measure_text(mono_font, native_mono, expanded_gap).x;
                }
                size_t len = std::min<size_t>(sp.length, line_str.size() - sp.start);
                std::string_view slice(line_str.data() + sp.start, len);
                std::string expanded = expand_tabs(slice, cfg.tab_size);
                Color tc = token_color(palette, sp.kind);
                draw::text(dl, mono_font, native_mono, cur_x, text_y, tc, expanded);
                cur_x += draw::measure_text(mono_font, native_mono, expanded).x;
                covered = sp.start + len;
            }
            if (covered < line_str.size()) {
                std::string_view tail(line_str.data() + covered, line_str.size() - covered);
                std::string expanded_tail = expand_tabs(tail, cfg.tab_size);
                draw::text(dl, mono_font, native_mono, cur_x, text_y, palette.plain, expanded_tail);
            }
        }
    }

    size_t cls = doc->buffer().line_start(cursor_lc.line);
    std::string cline = doc->buffer().line_text(cursor_lc.line);
    size_t crel = std::min(doc->cursor() - cls, cline.size());
    float target_cx = text_area.x + pad_left + measure_line_prefix(mono_font, native_mono, cline, crel, cfg.tab_size) - scroll_x_.current;
    float target_cy = text_area.y + pad_top + static_cast<float>(cursor_lc.line) * line_h - scroll_y_.current;

    if (!caret_init_ || !anim_on) {
        caret_x_.snap(target_cx);
        caret_y_.snap(target_cy);
        caret_init_ = true;
    } else {
        caret_x_.target = target_cx;
        caret_y_.target = target_cy;
        caret_x_.speed = 32.0f * cfg.animation_speed;
        caret_y_.speed = 32.0f * cfg.animation_speed;
        out_animating |= caret_x_.step(dt);
        out_animating |= caret_y_.step(dt);
    }

    draw::caret(dl, caret_x_.current, caret_y_.current + 1.0f, line_h - 2.0f,
                u.cursor, time_sec, last_blink_reset_, cfg.caret_blink);
    if (cfg.caret_blink) {
        out_animating = true;
    }

    if (max_scroll_y > 1.0f) {
        float arrow_h = sb_bar.w;
        Rect sb_up{sb_bar.x, sb_bar.y, sb_bar.w, arrow_h};
        Rect sb_down{sb_bar.x, sb_bar.bottom() - arrow_h, sb_bar.w, arrow_h};
        Rect sb_track{sb_bar.x, sb_up.bottom(), sb_bar.w, std::max(10.0f, sb_bar.h - arrow_h * 2.0f)};

        draw::fill_rect(dl, sb_bar, u.bg_sidebar.with_alpha(180));
        draw::line(dl, sb_bar.x, sb_bar.y, sb_bar.x, sb_bar.bottom(), u.border.with_alpha(90), 1.0f);

        auto h_up = draw::hit_test(sb_up, blocked);
        auto h_dn = draw::hit_test(sb_down, blocked);
        if (h_up.hovered) draw::fill_rect(dl, sb_up, u.bg_hover);
        if (h_dn.hovered) draw::fill_rect(dl, sb_down, u.bg_hover);

        float tri_s = 3.2f * scale;
        float ucx = sb_up.x + sb_up.w * 0.5f;
        float ucy = sb_up.y + sb_up.h * 0.5f;
        dl->AddTriangleFilled(ImVec2(ucx, ucy - tri_s * 0.6f),
                              ImVec2(ucx - tri_s, ucy + tri_s * 0.6f),
                              ImVec2(ucx + tri_s, ucy + tri_s * 0.6f),
                              (h_up.hovered ? u.text_primary : u.text_secondary).to_u32());

        float dcx = sb_down.x + sb_down.w * 0.5f;
        float dcy = sb_down.y + sb_down.h * 0.5f;
        dl->AddTriangleFilled(ImVec2(dcx, dcy + tri_s * 0.6f),
                              ImVec2(dcx - tri_s, dcy - tri_s * 0.6f),
                              ImVec2(dcx + tri_s, dcy - tri_s * 0.6f),
                              (h_dn.hovered ? u.text_primary : u.text_secondary).to_u32());

        if (h_up.clicked || (h_up.held && io.MouseDownDuration[0] > 0.25f)) {
            scroll_y_.target = std::clamp(scroll_y_.target - line_h * 3.0f, 0.0f, max_scroll_y);
            if (!anim_on) scroll_y_.snap(scroll_y_.target);
        }
        if (h_dn.clicked || (h_dn.held && io.MouseDownDuration[0] > 0.25f)) {
            scroll_y_.target = std::clamp(scroll_y_.target + line_h * 3.0f, 0.0f, max_scroll_y);
            if (!anim_on) scroll_y_.snap(scroll_y_.target);
        }

        if (!find_matches.empty()) {
            size_t total_len = std::max<size_t>(1, doc->buffer().size());
            size_t step = std::max<size_t>(1, find_matches.size() / 200);
            for (size_t mi = 0; mi < find_matches.size(); mi += step) {
                float mf = static_cast<float>(find_matches[mi]) / static_cast<float>(total_len);
                float my = sb_track.y + mf * sb_track.h;
                draw::fill_rect(dl, Rect{sb_track.x + 2.0f, my, sb_track.w - 4.0f, 2.0f}, u.accent.with_alpha(180));
            }
        }

        float ratio = text_area.h / content_h;
        float thumb_h = std::max(28.0f * scale, sb_track.h * ratio);
        float frac = scroll_y_.current / max_scroll_y;
        float thumb_y = sb_track.y + frac * (sb_track.h - thumb_h);
        Rect thumb{sb_track.x + 3.0f * scale, thumb_y, sb_track.w - 6.0f * scale, thumb_h};

        bool sb_hover = sb_bar.contains(io.MousePos.x, io.MousePos.y) || sb_dragging_;
        bool thumb_hover = thumb.contains(io.MousePos.x, io.MousePos.y);
        scrollbar_alpha_.target = (sb_hover || thumb_hover) ? 1.0f : 0.65f;
        if (!anim_on) {
            scrollbar_alpha_.snap(scrollbar_alpha_.target);
        } else {
            scrollbar_alpha_.speed = 14.0f * cfg.animation_speed;
            out_animating |= scrollbar_alpha_.step(dt);
        }

        if (!blocked && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (thumb_hover) {
                sb_dragging_ = true;
                sb_drag_offset_ = io.MousePos.y - thumb_y;
            } else if (sb_track.contains(io.MousePos.x, io.MousePos.y)) {
                sb_dragging_ = true;
                sb_drag_offset_ = thumb_h * 0.5f;
            }
        }
        if (sb_dragging_) {
            if (io.MouseDown[0]) {
                float new_ty = std::clamp(io.MousePos.y - sb_drag_offset_, sb_track.y, sb_track.bottom() - thumb_h);
                float new_frac = (new_ty - sb_track.y) / std::max(1.0f, sb_track.h - thumb_h);
                scroll_y_.snap(std::clamp(new_frac * max_scroll_y, 0.0f, max_scroll_y));
            } else {
                sb_dragging_ = false;
            }
        }

        Color tcol = sb_dragging_ ? u.text_secondary : (thumb_hover ? u.text_muted : u.scrollbar);
        draw::fill_rounded_rect(dl, thumb, tcol.with_alpha_f(scrollbar_alpha_.current), thumb.w * 0.5f);
    }

    if (find_anim_.current > 0.02f) {
        float a = find_anim_.current;
        draw::fill_rounded_rect(dl, Rect{find_rect.x + 1.0f, find_rect.y + 2.0f, find_rect.w, find_rect.h},
                                Color::rgb(0, 0, 0, static_cast<uint8_t>(90.0f * a)), 6.0f * scale);
        draw::fill_rounded_rect(dl, find_rect, u.bg_panel.with_alpha_f(a), 6.0f * scale);
        draw::stroke_rounded_rect(dl, find_rect, u.border.with_alpha_f(a), 6.0f * scale, 1.0f);

        float fsz = ui_font->FontSize;
        float btn_sz = find_rect.h - 10.0f * scale;
        float btn_y = find_rect.y + 5.0f * scale;
        Rect close_r{find_rect.right() - btn_sz - 6.0f * scale, btn_y, btn_sz, btn_sz};
        Rect next_r {close_r.x - btn_sz - 3.0f * scale, btn_y, btn_sz, btn_sz};
        Rect prev_r {next_r.x - btn_sz - 3.0f * scale, btn_y, btn_sz, btn_sz};
        Rect case_r {prev_r.x - btn_sz - 4.0f * scale, btn_y, btn_sz, btn_sz};

        char count_buf[32]{};
        if (!find_input_.text.empty()) {
            if (find_matches.empty()) {
                std::snprintf(count_buf, sizeof(count_buf), "No results");
            } else {
                std::snprintf(count_buf, sizeof(count_buf), "%d of %zu", active_match_idx + 1, find_matches.size());
            }
        }
        Vec2 csz = draw::measure_text(ui_font, fsz - 1.5f * scale, count_buf);
        float count_w = find_input_.text.empty() ? 0.0f : (csz.x + 10.0f * scale);
        float text_x = find_rect.x + 28.0f * scale;
        float input_w = std::max(40.0f, case_r.x - text_x - count_w - 6.0f * scale);
        Rect input_clip{text_x, find_rect.y, input_w, find_rect.h};

        draw::icon_search(dl, find_rect.x + 15.0f * scale, find_rect.y + find_rect.h * 0.5f,
                          11.0f * scale, u.text_muted.with_alpha_f(a));

        if (find_input_.text.empty()) {
            Vec2 qsz = draw::measure_text(ui_font, fsz, "Find...");
            draw::text_clipped(dl, ui_font, fsz, input_clip,
                               text_x, find_rect.y + (find_rect.h - qsz.y) * 0.5f,
                               u.text_muted.with_alpha_f(a), "Find...");
        } else {
            Vec2 qsz = draw::measure_text(ui_font, fsz, find_input_.text);
            find_input_.draw_selection(dl, ui_font, fsz, text_x,
                                       find_rect.y + (find_rect.h - qsz.y) * 0.5f, qsz.y,
                                       u.selection.with_alpha_f(a));
            draw::text_clipped(dl, ui_font, fsz, input_clip,
                               text_x, find_rect.y + (find_rect.h - qsz.y) * 0.5f,
                               u.text_primary.with_alpha_f(a), find_input_.text);
        }

        if (find_open_ && find_focused_) {
            std::string_view prefix(find_input_.text.data(), std::min(find_input_.cursor, find_input_.text.size()));
            float cx = text_x + draw::measure_text(ui_font, fsz, prefix).x;
            float ch = fsz + 2.0f * scale;
            draw::caret(dl, cx, find_rect.y + (find_rect.h - ch) * 0.5f, ch,
                        u.cursor.with_alpha_f(a), time_sec, find_input_.last_edit_time, cfg.caret_blink);
            if (cfg.caret_blink) out_animating = true;
        }

        if (!find_input_.text.empty()) {
            Color cc = find_matches.empty() ? Color::rgb(220, 95, 95).with_alpha_f(a) : u.text_muted.with_alpha_f(a);
            draw::text(dl, ui_font, fsz - 1.5f * scale,
                       case_r.x - csz.x - 6.0f * scale,
                       find_rect.y + (find_rect.h - csz.y) * 0.5f, cc, count_buf);
        }

        auto hcase = draw::hit_test(case_r, blocked);
        if (hcase.hovered || find_case_sensitive_) {
            draw::fill_rounded_rect(dl, case_r, (find_case_sensitive_ ? u.bg_active : u.bg_hover).with_alpha_f(a), 4.0f * scale);
        }
        if (find_case_sensitive_) {
            draw::stroke_rounded_rect(dl, case_r, u.accent.with_alpha_f(a), 4.0f * scale, 1.0f);
        }
        if (hcase.hovered) tooltips.register_hover(2004, case_r, "Match Case");
        Vec2 aasz = draw::measure_text(ui_font, fsz - 1.5f * scale, "Aa");
        draw::text(dl, ui_font, fsz - 1.5f * scale,
                   case_r.x + (case_r.w - aasz.x) * 0.5f,
                   case_r.y + (case_r.h - aasz.y) * 0.5f,
                   (find_case_sensitive_ ? u.text_primary : u.text_secondary).with_alpha_f(a), "Aa");

        auto hprev = draw::hit_test(prev_r, blocked);
        if (hprev.hovered) {
            draw::fill_rounded_rect(dl, prev_r, u.bg_hover.with_alpha_f(a), 4.0f * scale);
            tooltips.register_hover(2002, prev_r, "Previous Match", "Shift+Enter");
        }
        {
            float pcx = prev_r.x + prev_r.w * 0.5f;
            float pcy = prev_r.y + prev_r.h * 0.5f;
            float s = 3.5f * scale;
            draw::line(dl, pcx - s, pcy + s * 0.5f, pcx, pcy - s * 0.5f, u.text_secondary.with_alpha_f(a), 1.4f);
            draw::line(dl, pcx, pcy - s * 0.5f, pcx + s, pcy + s * 0.5f, u.text_secondary.with_alpha_f(a), 1.4f);
        }

        auto hnext = draw::hit_test(next_r, blocked);
        if (hnext.hovered) {
            draw::fill_rounded_rect(dl, next_r, u.bg_hover.with_alpha_f(a), 4.0f * scale);
            tooltips.register_hover(2003, next_r, "Next Match", "Enter");
        }
        {
            float ncx = next_r.x + next_r.w * 0.5f;
            float ncy = next_r.y + next_r.h * 0.5f;
            float s = 3.5f * scale;
            draw::line(dl, ncx - s, ncy - s * 0.5f, ncx, ncy + s * 0.5f, u.text_secondary.with_alpha_f(a), 1.4f);
            draw::line(dl, ncx, ncy + s * 0.5f, ncx + s, ncy - s * 0.5f, u.text_secondary.with_alpha_f(a), 1.4f);
        }

        auto hfc = draw::hit_test(close_r, blocked);
        if (hfc.hovered) {
            draw::fill_rounded_rect(dl, close_r, u.bg_hover.with_alpha_f(a), 4.0f * scale);
            tooltips.register_hover(2001, close_r, "Close Find", "Esc");
        }
        draw::icon_close(dl, close_r.x + close_r.w * 0.5f, close_r.y + close_r.h * 0.5f,
                         9.0f * scale, u.text_secondary.with_alpha_f(a));
        if (hfc.clicked) close_find();

        auto jump_to_match = [&](int idx) {
            if (find_matches.empty()) return;
            int n = static_cast<int>(find_matches.size());
            int wrapped = ((idx % n) + n) % n;
            size_t pos = find_matches[static_cast<size_t>(wrapped)];
            doc->set_cursor(pos, false);
            doc->set_cursor(pos + find_input_.text.size(), true);
            ensure_cursor_visible(mono_font, native_mono, *doc, text_area, line_h, cfg.tab_size);
        };

        if (hcase.clicked) {
            find_case_sensitive_ = !find_case_sensitive_;
            if (!find_input_.text.empty()) {
                std::string full_text = doc->buffer().full_text();
                find_matches = find_all_matches(full_text, find_input_.text, find_case_sensitive_);
                if (!find_matches.empty()) jump_to_match(0);
            }
        }
        if (hnext.clicked && !find_matches.empty()) {
            jump_to_match(active_match_idx + 1);
        }
        if (hprev.clicked && !find_matches.empty()) {
            jump_to_match(active_match_idx - 1);
        }

        if (find_open_ && find_focused_ && !blocked) {
            bool submitted = false;
            bool cancelled = false;
            bool changed = find_input_.handle_input(time_sec, submitted, cancelled);
            if (cancelled) {
                close_find();
            } else if (submitted && !find_matches.empty()) {
                jump_to_match(io.KeyShift ? (active_match_idx - 1) : (active_match_idx + 1));
            } else if (changed && !find_input_.text.empty()) {
                std::string full_text = doc->buffer().full_text();
                find_matches = find_all_matches(full_text, find_input_.text, find_case_sensitive_);
                if (!find_matches.empty()) {
                    size_t cur_off = doc->sel_start();
                    int best = 0;
                    for (size_t mi = 0; mi < find_matches.size(); ++mi) {
                        if (find_matches[mi] >= cur_off) {
                            best = static_cast<int>(mi);
                            break;
                        }
                    }
                    jump_to_match(best);
                }
            }
        }
    }

    dl->PopClipRect();
    dl->PopClipRect();

    return action;
}

}
