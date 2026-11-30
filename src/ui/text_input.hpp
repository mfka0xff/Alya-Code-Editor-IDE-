#pragma once

#include "core/types.hpp"
#include "core/utf8.hpp"
#include "ui/draw.hpp"

#include <algorithm>
#include <imgui.h>
#include <string>

namespace alya {

struct TextInputState {
    std::string text;
    size_t cursor = 0;
    size_t anchor = 0;
    double last_edit_time = 0.0;

    bool has_selection() const { return cursor != anchor; }
    size_t sel_start() const { return std::min(cursor, anchor); }
    size_t sel_end() const { return std::max(cursor, anchor); }

    void clear(double time_sec) {
        text.clear();
        cursor = 0;
        anchor = 0;
        last_edit_time = time_sec;
    }

    void set(std::string value, double time_sec) {
        text = std::move(value);
        cursor = text.size();
        anchor = cursor;
        last_edit_time = time_sec;
    }

    void select_all(double time_sec) {
        anchor = 0;
        cursor = text.size();
        last_edit_time = time_sec;
    }

    void delete_selection() {
        if (!has_selection()) return;
        size_t s = sel_start();
        size_t e = sel_end();
        text.erase(s, e - s);
        cursor = s;
        anchor = s;
    }

    void draw_selection(ImDrawList* dl, ImFont* font, float font_size,
                        float text_x, float y, float h, Color sel_col) const {
        if (!has_selection()) return;
        size_t s = std::min(sel_start(), text.size());
        size_t e = std::min(sel_end(), text.size());
        if (s >= e) return;
        float sx = text_x + draw::measure_text(font, font_size, std::string_view(text.data(), s)).x;
        float ex = text_x + draw::measure_text(font, font_size, std::string_view(text.data(), e)).x;
        draw::fill_rounded_rect(dl, Rect{sx, y, std::max(2.0f, ex - sx), h}, sel_col, 2.0f);
    }

    bool handle_input(double time_sec, bool& out_submitted, bool& out_cancelled) {
        out_submitted = false;
        out_cancelled = false;
        bool changed = false;
        ImGuiIO& io = ImGui::GetIO();

        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            out_cancelled = true;
            return false;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Enter, true) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, true)) {
            out_submitted = true;
            return false;
        }

        cursor = std::min(cursor, text.size());
        anchor = std::min(anchor, text.size());

        bool right_alt = ImGui::IsKeyDown(ImGuiKey_RightAlt);
        bool ctrl = io.KeyCtrl && !io.KeyAlt && !right_alt;
        bool pure_left_alt = io.KeyAlt && !io.KeyCtrl && !right_alt;

        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_A, false)) {
            select_all(time_sec);
            return false;
        }

        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_C, false) && has_selection()) {
            std::string sub = text.substr(sel_start(), sel_end() - sel_start());
            ImGui::SetClipboardText(sub.c_str());
            return false;
        }

        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_X, false) && has_selection()) {
            std::string sub = text.substr(sel_start(), sel_end() - sel_start());
            ImGui::SetClipboardText(sub.c_str());
            delete_selection();
            last_edit_time = time_sec;
            return true;
        }

        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true)) {
            if (!io.KeyShift && has_selection()) {
                cursor = sel_start();
                anchor = cursor;
            } else {
                cursor = utf8::prev_char(text, cursor);
                if (!io.KeyShift) anchor = cursor;
            }
            last_edit_time = time_sec;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, true)) {
            if (!io.KeyShift && has_selection()) {
                cursor = sel_end();
                anchor = cursor;
            } else {
                cursor = utf8::next_char(text, cursor);
                if (!io.KeyShift) anchor = cursor;
            }
            last_edit_time = time_sec;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
            cursor = 0;
            if (!io.KeyShift) anchor = cursor;
            last_edit_time = time_sec;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_End, false)) {
            cursor = text.size();
            if (!io.KeyShift) anchor = cursor;
            last_edit_time = time_sec;
        }

        if (ImGui::IsKeyPressed(ImGuiKey_Backspace, true)) {
            if (has_selection()) {
                delete_selection();
                last_edit_time = time_sec;
                changed = true;
            } else if (cursor > 0) {
                size_t prev = utf8::prev_char(text, cursor);
                text.erase(prev, cursor - prev);
                cursor = prev;
                anchor = prev;
                last_edit_time = time_sec;
                changed = true;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Delete, true)) {
            if (has_selection()) {
                delete_selection();
                last_edit_time = time_sec;
                changed = true;
            } else if (cursor < text.size()) {
                size_t next = utf8::next_char(text, cursor);
                text.erase(cursor, next - cursor);
                last_edit_time = time_sec;
                changed = true;
            }
        }

        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_V, true)) {
            const char* clip = ImGui::GetClipboardText();
            if (clip && *clip) {
                std::string clean;
                for (const char* p = clip; *p; ++p) {
                    if (*p != '\r' && *p != '\n') clean.push_back(*p);
                }
                if (!clean.empty()) {
                    delete_selection();
                    text.insert(cursor, clean);
                    cursor += clean.size();
                    anchor = cursor;
                    last_edit_time = time_sec;
                    changed = true;
                }
            }
        }

        if (!ctrl && !pure_left_alt && !io.InputQueueCharacters.empty()) {
            std::string ins;
            for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
                ImWchar ch = io.InputQueueCharacters[i];
                if (ch >= 32 && ch != 127) {
                    ins += utf8::encode_codepoint(static_cast<uint32_t>(ch));
                }
            }
            if (!ins.empty()) {
                delete_selection();
                text.insert(cursor, ins);
                cursor += ins.size();
                anchor = cursor;
                last_edit_time = time_sec;
                changed = true;
            }
        }

        return changed;
    }
};

}
