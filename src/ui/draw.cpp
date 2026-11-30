#include "ui/draw.hpp"

#include <cmath>

namespace alya::draw {

void fill_rect(ImDrawList* dl, Rect r, Color c) {
    if (c.a == 0 || r.w <= 0.0f || r.h <= 0.0f) return;
    dl->AddRectFilled(ImVec2(r.x, r.y), ImVec2(r.right(), r.bottom()), c.to_u32());
}

void fill_rounded_rect(ImDrawList* dl, Rect r, Color c, float radius) {
    if (c.a == 0 || r.w <= 0.0f || r.h <= 0.0f) return;
    dl->AddRectFilled(ImVec2(r.x, r.y), ImVec2(r.right(), r.bottom()), c.to_u32(), radius);
}

void stroke_rect(ImDrawList* dl, Rect r, Color c, float thickness) {
    if (c.a == 0 || r.w <= 0.0f || r.h <= 0.0f) return;
    dl->AddRect(ImVec2(r.x, r.y), ImVec2(r.right(), r.bottom()), c.to_u32(), 0.0f, 0, thickness);
}

void stroke_rounded_rect(ImDrawList* dl, Rect r, Color c, float radius, float thickness) {
    if (c.a == 0 || r.w <= 0.0f || r.h <= 0.0f) return;
    dl->AddRect(ImVec2(r.x, r.y), ImVec2(r.right(), r.bottom()), c.to_u32(), radius, 0, thickness);
}

void line(ImDrawList* dl, float x1, float y1, float x2, float y2, Color c, float thickness) {
    if (c.a == 0) return;
    dl->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), c.to_u32(), thickness);
}

void circle_filled(ImDrawList* dl, float cx, float cy, float radius, Color c) {
    if (c.a == 0 || radius <= 0.0f) return;
    dl->AddCircleFilled(ImVec2(cx, cy), radius, c.to_u32(), 16);
}

void text(ImDrawList* dl, ImFont* font, float size, float x, float y, Color c, std::string_view str) {
    if (str.empty() || c.a == 0) return;
    float draw_size = (size <= 0.0f) ? font->FontSize : size;
    dl->AddText(font, draw_size, ImVec2(std::round(x), std::round(y)), c.to_u32(),
                str.data(), str.data() + str.size());
}

void text_clipped(ImDrawList* dl, ImFont* font, float size, Rect clip, float x, float y, Color c, std::string_view str) {
    if (str.empty() || c.a == 0) return;
    float draw_size = (size <= 0.0f) ? font->FontSize : size;
    dl->PushClipRect(ImVec2(clip.x, clip.y), ImVec2(clip.right(), clip.bottom()), true);
    dl->AddText(font, draw_size, ImVec2(std::round(x), std::round(y)), c.to_u32(),
                str.data(), str.data() + str.size());
    dl->PopClipRect();
}

Vec2 measure_text(ImFont* font, float size, std::string_view str) {
    float draw_size = (size <= 0.0f) ? font->FontSize : size;
    if (str.empty()) return Vec2{0.0f, draw_size};
    ImVec2 sz = font->CalcTextSizeA(draw_size, 100000.0f, 0.0f, str.data(), str.data() + str.size());
    return Vec2{sz.x, sz.y};
}

void icon_close(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float h = size * 0.42f;
    dl->AddLine(ImVec2(cx - h, cy - h), ImVec2(cx + h, cy + h), c.to_u32(), 1.35f);
    dl->AddLine(ImVec2(cx + h, cy - h), ImVec2(cx - h, cy + h), c.to_u32(), 1.35f);
}

void icon_minimize(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float h = size * 0.45f;
    dl->AddLine(ImVec2(cx - h, cy + 0.5f), ImVec2(cx + h, cy + 0.5f), c.to_u32(), 1.35f);
}

void icon_maximize(ImDrawList* dl, float cx, float cy, float size, bool maximized, Color c) {
    float h = size * 0.42f;
    if (!maximized) {
        dl->AddRect(ImVec2(cx - h, cy - h), ImVec2(cx + h, cy + h), c.to_u32(), 1.0f, 0, 1.3f);
    } else {
        float off = h * 0.3f;
        dl->AddRect(ImVec2(cx - h + off, cy - h), ImVec2(cx + h, cy + h - off), c.to_u32(), 1.0f, 0, 1.2f);
        dl->AddRectFilled(ImVec2(cx - h, cy - h + off), ImVec2(cx + h - off, cy + h), c.with_alpha(40).to_u32());
        dl->AddRect(ImVec2(cx - h, cy - h + off), ImVec2(cx + h - off, cy + h), c.to_u32(), 1.0f, 0, 1.2f);
    }
}

void icon_chevron(ImDrawList* dl, float cx, float cy, float size, bool expanded, Color c) {
    float h = size * 0.35f;
    if (expanded) {
        dl->AddLine(ImVec2(cx - h, cy - h * 0.45f), ImVec2(cx, cy + h * 0.55f), c.to_u32(), 1.4f);
        dl->AddLine(ImVec2(cx, cy + h * 0.55f), ImVec2(cx + h, cy - h * 0.45f), c.to_u32(), 1.4f);
    } else {
        dl->AddLine(ImVec2(cx - h * 0.45f, cy - h), ImVec2(cx + h * 0.55f, cy), c.to_u32(), 1.4f);
        dl->AddLine(ImVec2(cx + h * 0.55f, cy), ImVec2(cx - h * 0.45f, cy + h), c.to_u32(), 1.4f);
    }
}

void icon_folder(ImDrawList* dl, float cx, float cy, float size, bool open, Color c) {
    float w = size * 0.9f;
    float h = size * 0.72f;
    float x0 = cx - w * 0.5f;
    float y0 = cy - h * 0.5f;
    dl->AddRect(ImVec2(x0, y0 + h * 0.2f), ImVec2(x0 + w, y0 + h), c.to_u32(), 1.5f, 0, 1.2f);
    dl->AddLine(ImVec2(x0, y0 + h * 0.2f), ImVec2(x0 + w * 0.42f, y0 + h * 0.2f), c.to_u32(), 1.2f);
    dl->AddLine(ImVec2(x0 + w * 0.08f, y0), ImVec2(x0 + w * 0.38f, y0), c.to_u32(), 1.2f);
    if (open) {
        dl->AddLine(ImVec2(x0 + 2.0f, y0 + h * 0.48f), ImVec2(x0 + w - 2.0f, y0 + h * 0.48f), c.to_u32(), 1.1f);
    }
}

void icon_file(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float w = size * 0.72f;
    float h = size * 0.88f;
    float x0 = cx - w * 0.5f;
    float y0 = cy - h * 0.5f;
    float fold = w * 0.32f;
    ImVec2 pts[5] = {
        ImVec2(x0, y0),
        ImVec2(x0 + w - fold, y0),
        ImVec2(x0 + w, y0 + fold),
        ImVec2(x0 + w, y0 + h),
        ImVec2(x0, y0 + h)
    };
    dl->AddPolyline(pts, 5, c.to_u32(), ImDrawFlags_Closed, 1.2f);
}

void icon_sidebar(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float w = size * 0.9f;
    float h = size * 0.76f;
    float x0 = cx - w * 0.5f;
    float y0 = cy - h * 0.5f;
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), c.to_u32(), 2.0f, 0, 1.25f);
    dl->AddLine(ImVec2(x0 + w * 0.34f, y0), ImVec2(x0 + w * 0.34f, y0 + h), c.to_u32(), 1.25f);
}

void icon_palette(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float r = size * 0.45f;
    dl->AddCircle(ImVec2(cx, cy), r, c.to_u32(), 18, 1.25f);
    dl->AddCircleFilled(ImVec2(cx - r * 0.38f, cy - r * 0.15f), 1.4f, c.to_u32(), 8);
    dl->AddCircleFilled(ImVec2(cx + r * 0.32f, cy - r * 0.25f), 1.4f, c.to_u32(), 8);
    dl->AddCircleFilled(ImVec2(cx + r * 0.12f, cy + r * 0.35f), 1.4f, c.to_u32(), 8);
}

void icon_search(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float r = size * 0.32f;
    float ox = cx - size * 0.1f;
    float oy = cy - size * 0.1f;
    dl->AddCircle(ImVec2(ox, oy), r, c.to_u32(), 16, 1.3f);
    float d = r * 0.72f;
    dl->AddLine(ImVec2(ox + d, oy + d), ImVec2(cx + size * 0.42f, cy + size * 0.42f), c.to_u32(), 1.4f);
}

void icon_plus(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float h = size * 0.4f;
    dl->AddLine(ImVec2(cx - h, cy), ImVec2(cx + h, cy), c.to_u32(), 1.35f);
    dl->AddLine(ImVec2(cx, cy - h), ImVec2(cx, cy + h), c.to_u32(), 1.35f);
}

void icon_settings(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float r_outer = size * 0.44f;
    float r_inner = size * 0.18f;
    dl->AddCircle(ImVec2(cx, cy), r_inner, c.to_u32(), 14, 1.25f);
    dl->AddCircle(ImVec2(cx, cy), r_outer * 0.72f, c.to_u32(), 16, 1.2f);
    for (int i = 0; i < 6; ++i) {
        float ang = static_cast<float>(i) * 1.0471975f;
        float x0 = cx + std::cos(ang) * (r_outer * 0.68f);
        float y0 = cy + std::sin(ang) * (r_outer * 0.68f);
        float x1 = cx + std::cos(ang) * r_outer;
        float y1 = cy + std::sin(ang) * r_outer;
        dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), c.to_u32(), 1.5f);
    }
}

void icon_terminal(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float w = size * 0.92f;
    float h = size * 0.76f;
    float x0 = cx - w * 0.5f;
    float y0 = cy - h * 0.5f;
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), c.to_u32(), 2.0f, 0, 1.2f);
    float px = x0 + w * 0.25f;
    float py = cy;
    dl->AddLine(ImVec2(px, py - h * 0.18f), ImVec2(px + w * 0.18f, py), c.to_u32(), 1.3f);
    dl->AddLine(ImVec2(px + w * 0.18f, py), ImVec2(px, py + h * 0.18f), c.to_u32(), 1.3f);
    dl->AddLine(ImVec2(px + w * 0.28f, py + h * 0.18f), ImVec2(px + w * 0.52f, py + h * 0.18f), c.to_u32(), 1.3f);
}

void icon_file_plus(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float w = size * 0.68f;
    float h = size * 0.84f;
    float x0 = cx - w * 0.55f;
    float y0 = cy - h * 0.5f;
    float fold = w * 0.34f;
    ImVec2 pts[5] = {
        ImVec2(x0, y0),
        ImVec2(x0 + w - fold, y0),
        ImVec2(x0 + w, y0 + fold),
        ImVec2(x0 + w, y0 + h * 0.55f),
        ImVec2(x0, y0 + h)
    };
    dl->AddPolyline(pts, 4, c.to_u32(), 0, 1.15f);
    dl->AddLine(ImVec2(x0, y0), ImVec2(x0, y0 + h), c.to_u32(), 1.15f);
    dl->AddLine(ImVec2(x0, y0 + h), ImVec2(x0 + w * 0.52f, y0 + h), c.to_u32(), 1.15f);

    float px = cx + size * 0.22f;
    float py = cy + size * 0.2f;
    float r = size * 0.22f;
    dl->AddLine(ImVec2(px - r, py), ImVec2(px + r, py), c.to_u32(), 1.3f);
    dl->AddLine(ImVec2(px, py - r), ImVec2(px, py + r), c.to_u32(), 1.3f);
}

void icon_folder_plus(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float w = size * 0.88f;
    float h = size * 0.68f;
    float x0 = cx - w * 0.5f;
    float y0 = cy - h * 0.5f;
    dl->AddLine(ImVec2(x0, y0), ImVec2(x0 + w * 0.38f, y0), c.to_u32(), 1.15f);
    dl->AddLine(ImVec2(x0, y0), ImVec2(x0, y0 + h), c.to_u32(), 1.15f);
    dl->AddLine(ImVec2(x0, y0 + h), ImVec2(x0 + w * 0.5f, y0 + h), c.to_u32(), 1.15f);
    dl->AddLine(ImVec2(x0, y0 + h * 0.22f), ImVec2(x0 + w, y0 + h * 0.22f), c.to_u32(), 1.15f);
    dl->AddLine(ImVec2(x0 + w, y0 + h * 0.22f), ImVec2(x0 + w, y0 + h * 0.55f), c.to_u32(), 1.15f);

    float px = cx + size * 0.22f;
    float py = cy + size * 0.22f;
    float r = size * 0.21f;
    dl->AddLine(ImVec2(px - r, py), ImVec2(px + r, py), c.to_u32(), 1.3f);
    dl->AddLine(ImVec2(px, py - r), ImVec2(px, py + r), c.to_u32(), 1.3f);
}

void icon_refresh(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float r = size * 0.38f;
    dl->PathArcTo(ImVec2(cx, cy), r, 0.35f, 5.25f, 14);
    dl->PathStroke(c.to_u32(), 0, 1.3f);
    float ax = cx + std::cos(5.25f) * r;
    float ay = cy + std::sin(5.25f) * r;
    dl->AddLine(ImVec2(ax, ay), ImVec2(ax - 3.5f, ay - 0.5f), c.to_u32(), 1.3f);
    dl->AddLine(ImVec2(ax, ay), ImVec2(ax - 0.5f, ay - 3.8f), c.to_u32(), 1.3f);
}

void icon_collapse_all(ImDrawList* dl, float cx, float cy, float size, Color c) {
    float w = size * 0.68f;
    float h = size * 0.68f;
    float x0 = cx - w * 0.5f - 1.0f;
    float y0 = cy - h * 0.5f + 1.0f;
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), c.to_u32(), 1.5f, 0, 1.15f);
    dl->AddLine(ImVec2(x0 + w * 0.24f, y0 + h * 0.5f), ImVec2(x0 + w * 0.76f, y0 + h * 0.5f), c.to_u32(), 1.25f);
    dl->AddLine(ImVec2(x0 + 2.5f, y0 - 2.5f), ImVec2(x0 + w + 2.5f, y0 - 2.5f), c.to_u32(), 1.1f);
    dl->AddLine(ImVec2(x0 + w + 2.5f, y0 - 2.5f), ImVec2(x0 + w + 2.5f, y0 + h - 2.5f), c.to_u32(), 1.1f);
}

void caret(ImDrawList* dl, float x, float y, float h, Color c, double time_sec, double last_reset, bool blink) {
    float alpha = 1.0f;
    if (blink) {
        double elapsed = time_sec - last_reset;
        if (elapsed >= 0.4) {
            alpha = 0.25f + 0.75f * (0.5f + 0.5f * static_cast<float>(std::cos((elapsed - 0.4) * 5.2)));
        }
    }
    fill_rect(dl, Rect{std::round(x), std::round(y), 1.8f, std::round(h)}, c.with_alpha_f(alpha));
}

HitState hit_test(Rect r, bool blocked) {
    HitState st{};
    if (blocked) {
        return st;
    }
    ImGuiIO& io = ImGui::GetIO();
    st.hovered = r.contains(io.MousePos.x, io.MousePos.y);
    if (st.hovered) {
        st.held = io.MouseDown[0];
        st.clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    }
    return st;
}

}
