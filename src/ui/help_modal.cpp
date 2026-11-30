#include "ui/help_modal.hpp"

#include "ui/draw.hpp"
#include "ui/tooltip.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace alya {

void HelpModal::render(ImDrawList* dl, ImFont* ui_font, ImFont* small_font, Rect viewport,
                       const AppConfig& cfg, float scale, float dt, bool blocked,
                       TooltipManager& tooltips, bool& out_animating) {
    open_anim_.target = open_ ? 1.0f : 0.0f;
    if (!cfg.animations_enabled) {
        open_anim_.snap(open_anim_.target);
    } else {
        open_anim_.speed = 22.0f * cfg.animation_speed;
        out_animating |= open_anim_.step(dt);
    }

    if (!open_ && open_anim_.current < 0.02f) {
        return;
    }

    const UiTheme& u = cfg.theme.ui;
    float a = open_anim_.current;

    draw::fill_rect(dl, viewport, Color::rgb(0, 0, 0, static_cast<uint8_t>(120.0f * a)));

    float modal_w = std::min(620.0f * scale, viewport.w - 48.0f * scale);
    float modal_h = std::min(560.0f * scale, viewport.h - 60.0f * scale);
    float y_off = (1.0f - a) * -14.0f * scale;
    Rect modal{
        viewport.x + (viewport.w - modal_w) * 0.5f,
        viewport.y + (viewport.h - modal_h) * 0.5f + y_off,
        modal_w,
        modal_h
    };

    draw::fill_rounded_rect(dl, modal, u.bg_panel.with_alpha_f(a), 8.0f * scale);
    draw::stroke_rounded_rect(dl, modal, u.border.with_alpha_f(a), 8.0f * scale, 1.0f);

    float ui_sz = ui_font->FontSize;
    float small_sz = small_font->FontSize;
    float header_h = 44.0f * scale;
    float pad = 20.0f * scale;

    Vec2 hsz = draw::measure_text(ui_font, ui_sz, "Alya Guide & Shortcuts");
    draw::text(dl, ui_font, ui_sz, modal.x + pad, modal.y + (header_h - hsz.y) * 0.5f,
               u.text_primary.with_alpha_f(a), "Alya Guide & Shortcuts");

    Rect close_r{modal.right() - 36.0f * scale, modal.y + (header_h - 24.0f * scale) * 0.5f,
                 24.0f * scale, 24.0f * scale};
    auto hcls = draw::hit_test(close_r, blocked || !open_);
    if (hcls.hovered) {
        draw::fill_rounded_rect(dl, close_r, u.bg_hover.with_alpha_f(a), 4.0f * scale);
        tooltips.register_hover(6001, close_r, "Close Help", "Esc");
    }
    draw::icon_close(dl, close_r.x + close_r.w * 0.5f, close_r.y + close_r.h * 0.5f,
                     10.0f * scale, (hcls.hovered ? u.text_primary : u.text_secondary).with_alpha_f(a));
    if (hcls.clicked) open_ = false;

    draw::line(dl, modal.x, modal.y + header_h, modal.right(), modal.y + header_h, u.border.with_alpha_f(a), 1.0f);

    ImGuiIO& io = ImGui::GetIO();
    if (open_ && !blocked) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            open_ = false;
        } else if (!just_opened_ && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !modal.contains(io.MousePos.x, io.MousePos.y)) {
            open_ = false;
        }
    }
    just_opened_ = false;

    Rect body{modal.x, modal.y + header_h + 1.0f, modal.w, modal.h - header_h - 1.0f};
    float content_h = content_h_ > 1.0f ? content_h_ : 780.0f * scale;
    float max_scroll = std::max(0.0f, content_h - body.h);
    if (open_ && !blocked && body.contains(io.MousePos.x, io.MousePos.y) && io.MouseWheel != 0.0f) {
        scroll_y_.target = std::clamp(scroll_y_.target - io.MouseWheel * 36.0f * scale, 0.0f, max_scroll);
    }
    scroll_y_.target = std::clamp(scroll_y_.target, 0.0f, max_scroll);
    if (!cfg.animations_enabled || !cfg.smooth_scroll) {
        scroll_y_.snap(scroll_y_.target);
    } else {
        scroll_y_.speed = 24.0f * cfg.animation_speed;
        out_animating |= scroll_y_.step(dt);
    }

    dl->PushClipRect(ImVec2(body.x, body.y), ImVec2(body.right(), body.bottom()), true);

    float y_start = std::round(body.y + 14.0f * scale) - std::round(scroll_y_.current);
    float y = y_start;
    float sec_step = std::round(small_sz + 8.0f * scale);
    float line_step = std::round(ui_sz + 7.0f * scale);
    float gap_step = std::round(10.0f * scale);
    float sc_row_h = std::round(24.0f * scale);
    float sc_step = std::round(27.0f * scale);

    auto section = [&](const char* title) {
        if (y + sec_step >= body.y && y <= body.bottom()) {
            draw::text(dl, small_font, small_sz, modal.x + pad, y, u.text_muted.with_alpha_f(a), title);
        }
        y += sec_step;
    };
    auto line_item = [&](const char* txt) {
        if (y + line_step >= body.y && y <= body.bottom()) {
            draw::text_clipped(dl, ui_font, ui_sz, Rect{modal.x + pad, y, modal.w - pad * 2.0f, ui_sz + 8.0f},
                               modal.x + pad, y, u.text_secondary.with_alpha_f(a), txt);
        }
        y += line_step;
    };

    section("WHAT IS ALYA");
    line_item("Alya is a lightweight, zero-bloat C++20 native code editor for Windows & Linux.");
    line_item("Every panel and text canvas is rendered directly via ImDrawList with no runtime bloat.");

    y += gap_step;
    section("HOW TO USE");
    line_item("1. Open a project folder via the folder icon or Ctrl+K to browse files in Explorer.");
    line_item("2. Use the Explorer header icons to create files/folders inline, refresh, or collapse.");
    line_item("3. Press Ctrl+P to jump to any file, or Ctrl+Shift+P for the command palette.");
    line_item("4. Press Ctrl+F inside any file to search and jump between all matches.");
    line_item("5. Customize animations, fonts, and colors anytime in Alya Settings (Ctrl+,) or Ctrl+T.");

    y += gap_step;
    section("LANGUAGE SYNTAX DETECTION");
    line_item("Auto-detects C, C++, Assembly, Rust, Zig, Go, Java, C#, Swift, Kotlin, Python,");
    line_item("JS/TS, PHP, Ruby, Lua, Perl, HTML, CSS, SQL, GLSL/HLSL, JSON/YAML/TOML, CMake,");
    line_item("and OS shells: Bash/Zsh, PowerShell (.ps1), Batch/CMD (.bat/.cmd), and AppleScript.");

    y += gap_step;
    section("KEYBOARD SHORTCUTS");

    struct ShortcutRow {
        const char* keys;
        const char* desc;
    };
    constexpr std::array<ShortcutRow, 14> kShortcuts{{
        {"Ctrl+P", "Quick open file in workspace"},
        {"Ctrl+Shift+P", "Open command palette"},
        {"F2", "Rename active file"},
        {"Ctrl+N / Ctrl+W", "New untitled tab / Close active tab"},
        {"Ctrl+O / Ctrl+K", "Open file / Open folder"},
        {"Ctrl+S / Ctrl+Shift+S", "Save / Save as"},
        {"Ctrl+F", "Find inside active file"},
        {"Ctrl+B", "Toggle Explorer sidebar"},
        {"Ctrl+,", "Open Alya Settings"},
        {"Ctrl+T", "Open Theme & Colors customizer"},
        {"Ctrl+D", "Duplicate current line"},
        {"Ctrl+Z / Ctrl+Y", "Undo / Redo"},
        {"Ctrl+= / Ctrl+-", "Increase / Decrease editor font size"},
        {"Ctrl+Tab", "Switch between open tabs"}
    }};

    for (const auto& sc : kShortcuts) {
        if (y + sc_row_h >= body.y && y <= body.bottom()) {
            Rect r{modal.x + pad, y, modal.w - pad * 2.0f, sc_row_h};
            draw::fill_rounded_rect(dl, r, u.bg_sidebar.with_alpha_f(a), 4.0f * scale);
            draw::text(dl, small_font, small_sz, r.x + 10.0f * scale, r.y + (r.h - small_sz) * 0.5f,
                       u.text_primary.with_alpha_f(a), sc.keys);
            draw::text(dl, small_font, small_sz, r.x + 168.0f * scale, r.y + (r.h - small_sz) * 0.5f,
                       u.text_secondary.with_alpha_f(a), sc.desc);
        }
        y += sc_step;
    }

    content_h_ = (y - y_start) + 28.0f * scale;

    if (max_scroll > 1.0f) {
        Rect sb_track{body.right() - 8.0f * scale, body.y + 4.0f * scale, 4.0f * scale, body.h - 8.0f * scale};
        float ratio = body.h / content_h;
        float thumb_h = std::max(24.0f * scale, sb_track.h * ratio);
        float frac = scroll_y_.current / max_scroll;
        float thumb_y = sb_track.y + frac * (sb_track.h - thumb_h);
        draw::fill_rounded_rect(dl, Rect{sb_track.x, thumb_y, sb_track.w, thumb_h},
                                u.scrollbar.with_alpha_f(a * 0.8f), 2.0f * scale);
    }

    dl->PopClipRect();
}

}
