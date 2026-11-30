#pragma once

#include "core/types.hpp"

#include <imgui.h>
#include <string_view>

namespace alya::draw {

void fill_rect(ImDrawList* dl, Rect r, Color c);
void fill_rounded_rect(ImDrawList* dl, Rect r, Color c, float radius);
void stroke_rect(ImDrawList* dl, Rect r, Color c, float thickness = 1.0f);
void stroke_rounded_rect(ImDrawList* dl, Rect r, Color c, float radius, float thickness = 1.0f);
void line(ImDrawList* dl, float x1, float y1, float x2, float y2, Color c, float thickness = 1.0f);
void circle_filled(ImDrawList* dl, float cx, float cy, float radius, Color c);

void text(ImDrawList* dl, ImFont* font, float size, float x, float y, Color c, std::string_view str);
void text_clipped(ImDrawList* dl, ImFont* font, float size, Rect clip, float x, float y, Color c, std::string_view str);
Vec2 measure_text(ImFont* font, float size, std::string_view str);

void icon_close(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_minimize(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_maximize(ImDrawList* dl, float cx, float cy, float size, bool maximized, Color c);
void icon_chevron(ImDrawList* dl, float cx, float cy, float size, bool expanded, Color c);
void icon_folder(ImDrawList* dl, float cx, float cy, float size, bool open, Color c);
void icon_file(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_sidebar(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_palette(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_search(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_plus(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_settings(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_terminal(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_file_plus(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_folder_plus(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_refresh(ImDrawList* dl, float cx, float cy, float size, Color c);
void icon_collapse_all(ImDrawList* dl, float cx, float cy, float size, Color c);

void caret(ImDrawList* dl, float x, float y, float h, Color c, double time_sec, double last_reset, bool blink);

struct HitState {
    bool hovered = false;
    bool held = false;
    bool clicked = false;
};

HitState hit_test(Rect r, bool blocked = false);

}
