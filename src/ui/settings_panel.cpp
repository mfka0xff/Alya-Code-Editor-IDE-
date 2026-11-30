#include "ui/settings_panel.hpp"

#include "ui/draw.hpp"
#include "ui/tooltip.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace alya {

SettingsAction SettingsPanel::render(ImDrawList* dl, ImFont* ui_font, ImFont* small_font, Rect viewport,
                                     AppConfig& cfg, float scale, float dt, bool blocked,
                                     TooltipManager& tooltips, bool& out_animating) {
    SettingsAction action{};
    open_anim_.target = open_ ? 1.0f : 0.0f;
    if (!cfg.animations_enabled) {
        open_anim_.snap(open_anim_.target);
    } else {
        open_anim_.speed = 22.0f * cfg.animation_speed;
        out_animating |= open_anim_.step(dt);
    }

    if (!open_ && open_anim_.current < 0.02f) {
        return action;
    }

    const UiTheme& u = cfg.theme.ui;
    float a = open_anim_.current;

    draw::fill_rect(dl, viewport, Color::rgb(0, 0, 0, static_cast<uint8_t>(115.0f * a)));

    float modal_w = std::min(560.0f * scale, viewport.w - 48.0f * scale);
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
    float pad = 18.0f * scale;

    Vec2 hsz = draw::measure_text(ui_font, ui_sz, "Alya Settings");
    draw::text(dl, ui_font, ui_sz, modal.x + pad, modal.y + (header_h - hsz.y) * 0.5f,
               u.text_primary.with_alpha_f(a), "Alya Settings");

    Rect close_r{modal.right() - 36.0f * scale, modal.y + (header_h - 24.0f * scale) * 0.5f,
                 24.0f * scale, 24.0f * scale};
    auto hcls = draw::hit_test(close_r, blocked || !open_);
    if (hcls.hovered) {
        draw::fill_rounded_rect(dl, close_r, u.bg_hover.with_alpha_f(a), 4.0f * scale);
        tooltips.register_hover(5001, close_r, "Close Alya Settings", "Esc");
    }
    draw::icon_close(dl, close_r.x + close_r.w * 0.5f, close_r.y + close_r.h * 0.5f,
                     10.0f * scale, (hcls.hovered ? u.text_primary : u.text_secondary).with_alpha_f(a));
    if (hcls.clicked) {
        open_ = false;
    }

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
    float content_h = content_h_ > 1.0f ? content_h_ : 600.0f * scale;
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

    float y_start = std::round(body.y + 12.0f * scale) - std::round(scroll_y_.current);
    float y = y_start;
    float row_h = std::round(34.0f * scale);
    bool hit_blocked = blocked || !open_ || !body.contains(io.MousePos.x, io.MousePos.y);

    auto draw_section = [&](const char* title) {
        Vec2 sz = draw::measure_text(small_font, small_sz, title);
        float step = std::round(sz.y + 10.0f * scale);
        if (y + step >= body.y && y <= body.bottom()) {
            draw::text(dl, small_font, small_sz, modal.x + pad, y + 4.0f * scale, u.text_muted.with_alpha_f(a), title);
        }
        y += step;
    };

    auto draw_toggle = [&](uint64_t tid, const char* label, const char* tip, bool& val) {
        if (y + row_h < body.y || y > body.bottom()) {
            y += row_h;
            return;
        }
        Rect row{modal.x + pad, y, modal.w - pad * 2.0f, row_h};
        float cy = row.y + row.h * 0.5f;
        Vec2 lsz = draw::measure_text(ui_font, ui_sz, label);
        draw::text(dl, ui_font, ui_sz, row.x, cy - lsz.y * 0.5f, u.text_primary.with_alpha_f(a), label);

        float sw_w = 40.0f * scale;
        float sw_h = 20.0f * scale;
        Rect sw{row.right() - sw_w, cy - sw_h * 0.5f, sw_w, sw_h};
        auto hs = draw::hit_test(sw, hit_blocked);
        if (hs.hovered) {
            tooltips.register_hover(tid, sw, tip);
        }
        Color track = val ? u.bg_active.with_alpha_f(a) : u.bg_sidebar.with_alpha_f(a);
        Color border_c = val ? u.accent.with_alpha_f(a) : u.border.with_alpha_f(a);
        draw::fill_rounded_rect(dl, sw, track, sw_h * 0.5f);
        draw::stroke_rounded_rect(dl, sw, border_c, sw_h * 0.5f, 1.0f);
        float knob_r = 6.5f * scale;
        float kx = val ? (sw.right() - knob_r - 3.5f * scale) : (sw.x + knob_r + 3.5f * scale);
        Color knob = val ? u.accent.with_alpha_f(a) : u.text_muted.with_alpha_f(a);
        draw::circle_filled(dl, kx, cy, knob_r, knob);

        if (hs.clicked) {
            val = !val;
            action.changed = true;
        }
        y += row_h;
    };

    auto draw_stepper = [&](uint64_t tid, const char* label, const char* tip, const char* val_text,
                           bool& out_dec, bool& out_inc) {
        if (y + row_h < body.y || y > body.bottom()) {
            out_dec = false;
            out_inc = false;
            y += row_h;
            return;
        }
        Rect row{modal.x + pad, y, modal.w - pad * 2.0f, row_h};
        float cy = row.y + row.h * 0.5f;
        Vec2 lsz = draw::measure_text(ui_font, ui_sz, label);
        draw::text(dl, ui_font, ui_sz, row.x, cy - lsz.y * 0.5f, u.text_primary.with_alpha_f(a), label);

        float bw = 24.0f * scale;
        float bh = 22.0f * scale;
        Rect inc_r{row.right() - bw, cy - bh * 0.5f, bw, bh};
        Rect val_r{inc_r.x - 56.0f * scale, cy - bh * 0.5f, 52.0f * scale, bh};
        Rect dec_r{val_r.x - bw - 4.0f * scale, cy - bh * 0.5f, bw, bh};

        auto hd = draw::hit_test(dec_r, hit_blocked);
        auto hi = draw::hit_test(inc_r, hit_blocked);
        if (hd.hovered || hi.hovered) {
            tooltips.register_hover(tid, dec_r, tip);
        }

        draw::fill_rounded_rect(dl, dec_r, (hd.hovered ? u.bg_active : u.bg_sidebar).with_alpha_f(a), 4.0f * scale);
        draw::stroke_rounded_rect(dl, dec_r, u.border.with_alpha_f(a), 4.0f * scale, 1.0f);
        Vec2 dsz = draw::measure_text(ui_font, ui_sz, "-");
        draw::text(dl, ui_font, ui_sz, dec_r.x + (dec_r.w - dsz.x) * 0.5f, cy - dsz.y * 0.5f,
                   u.text_primary.with_alpha_f(a), "-");

        Vec2 vsz = draw::measure_text(small_font, small_sz, val_text);
        draw::text(dl, small_font, small_sz, val_r.x + (val_r.w - vsz.x) * 0.5f, cy - vsz.y * 0.5f,
                   u.text_secondary.with_alpha_f(a), val_text);

        draw::fill_rounded_rect(dl, inc_r, (hi.hovered ? u.bg_active : u.bg_sidebar).with_alpha_f(a), 4.0f * scale);
        draw::stroke_rounded_rect(dl, inc_r, u.border.with_alpha_f(a), 4.0f * scale, 1.0f);
        Vec2 isz = draw::measure_text(ui_font, ui_sz, "+");
        draw::text(dl, ui_font, ui_sz, inc_r.x + (inc_r.w - isz.x) * 0.5f, cy - isz.y * 0.5f,
                   u.text_primary.with_alpha_f(a), "+");

        out_dec = hd.clicked;
        out_inc = hi.clicked;
        y += row_h;
    };

    draw_section("ANIMATIONS & MOTION");
    draw_toggle(5010, "Enable Animations", "Turn UI & scroll animations on or off", cfg.animations_enabled);

    {
        Rect row{modal.x + pad, y, modal.w - pad * 2.0f, row_h};
        float cy = row.y + row.h * 0.5f;
        Vec2 lsz = draw::measure_text(ui_font, ui_sz, "Animation Speed");
        draw::text(dl, ui_font, ui_sz, row.x, cy - lsz.y * 0.5f, u.text_primary.with_alpha_f(a), "Animation Speed");

        const float speeds[3] = {0.7f, 1.0f, 1.6f};
        const char* labels[3] = {"Smooth", "Normal", "Fast"};
        float seg_w = 58.0f * scale;
        float seg_h = 22.0f * scale;
        float sx = row.right() - seg_w * 3.0f - 8.0f * scale;
        for (int i = 0; i < 3; ++i) {
            Rect sr{sx + static_cast<float>(i) * (seg_w + 4.0f * scale), cy - seg_h * 0.5f, seg_w, seg_h};
            auto hs = draw::hit_test(sr, hit_blocked);
            bool active = std::abs(cfg.animation_speed - speeds[i]) < 0.12f;
            if (hs.hovered) {
                tooltips.register_hover(5011 + static_cast<uint64_t>(i), sr, "Set animation transition speed");
            }
            draw::fill_rounded_rect(dl, sr, (active ? u.bg_active : (hs.hovered ? u.bg_hover : u.bg_sidebar)).with_alpha_f(a), 4.0f * scale);
            draw::stroke_rounded_rect(dl, sr, (active ? u.accent : u.border).with_alpha_f(a), 4.0f * scale, 1.0f);
            Vec2 tsz = draw::measure_text(small_font, small_sz, labels[i]);
            draw::text(dl, small_font, small_sz, sr.x + (sr.w - tsz.x) * 0.5f, cy - tsz.y * 0.5f,
                       (active ? u.text_primary : u.text_secondary).with_alpha_f(a), labels[i]);
            if (hs.clicked) {
                cfg.animation_speed = speeds[i];
                action.changed = true;
            }
        }
        y += row_h;
    }

    draw_toggle(5015, "Smooth Scrolling", "Interpolated vertical & horizontal scroll", cfg.smooth_scroll);
    draw_toggle(5016, "Caret Blinking", "Blinking cursor in editor & inputs", cfg.caret_blink);

    y += 8.0f * scale;
    draw_section("EDITOR");

    {
        char fbuf[32]{};
        std::snprintf(fbuf, sizeof(fbuf), "%.0f px", cfg.font_size);
        bool dec = false;
        bool inc = false;
        draw_stepper(5020, "Editor Font Size", "Adjust code font size (Ctrl+= / Ctrl+-)", fbuf, dec, inc);
        if (dec && cfg.font_size > 10.0f) {
            cfg.font_size -= 1.0f;
            action.changed = true;
            action.font_changed = true;
        }
        if (inc && cfg.font_size < 28.0f) {
            cfg.font_size += 1.0f;
            action.changed = true;
            action.font_changed = true;
        }
    }

    {
        char lbuf[32]{};
        std::snprintf(lbuf, sizeof(lbuf), "%.2fx", cfg.line_height);
        bool dec = false;
        bool inc = false;
        draw_stepper(5021, "Line Height", "Adjust vertical spacing between code lines", lbuf, dec, inc);
        if (dec && cfg.line_height > 1.2f) {
            cfg.line_height = std::max(1.2f, cfg.line_height - 0.06f);
            action.changed = true;
        }
        if (inc && cfg.line_height < 1.85f) {
            cfg.line_height = std::min(1.85f, cfg.line_height + 0.06f);
            action.changed = true;
        }
    }

    {
        Rect row{modal.x + pad, y, modal.w - pad * 2.0f, row_h};
        float cy = row.y + row.h * 0.5f;
        Vec2 lsz = draw::measure_text(ui_font, ui_sz, "Tab Size");
        draw::text(dl, ui_font, ui_sz, row.x, cy - lsz.y * 0.5f, u.text_primary.with_alpha_f(a), "Tab Size");

        const int tabs[3] = {2, 4, 8};
        const char* tlabels[3] = {"2", "4", "8"};
        float seg_w = 36.0f * scale;
        float seg_h = 22.0f * scale;
        float sx = row.right() - seg_w * 3.0f - 8.0f * scale;
        for (int i = 0; i < 3; ++i) {
            Rect sr{sx + static_cast<float>(i) * (seg_w + 4.0f * scale), cy - seg_h * 0.5f, seg_w, seg_h};
            auto hs = draw::hit_test(sr, hit_blocked);
            bool active = (cfg.tab_size == tabs[i]);
            if (hs.hovered) {
                tooltips.register_hover(5022 + static_cast<uint64_t>(i), sr, "Spaces inserted per Tab");
            }
            draw::fill_rounded_rect(dl, sr, (active ? u.bg_active : (hs.hovered ? u.bg_hover : u.bg_sidebar)).with_alpha_f(a), 4.0f * scale);
            draw::stroke_rounded_rect(dl, sr, (active ? u.accent : u.border).with_alpha_f(a), 4.0f * scale, 1.0f);
            Vec2 tsz = draw::measure_text(small_font, small_sz, tlabels[i]);
            draw::text(dl, small_font, small_sz, sr.x + (sr.w - tsz.x) * 0.5f, cy - tsz.y * 0.5f,
                       (active ? u.text_primary : u.text_secondary).with_alpha_f(a), tlabels[i]);
            if (hs.clicked) {
                cfg.tab_size = tabs[i];
                action.changed = true;
            }
        }
        y += row_h;
    }

    draw_toggle(5026, "Show Line Numbers", "Toggle line number gutter", cfg.show_line_numbers);
    draw_toggle(5027, "Highlight Active Line", "Highlight background of current line", cfg.highlight_active_line);
    draw_toggle(5028, "Auto Indent", "Keep indentation on new lines", cfg.auto_indent);
    draw_toggle(5029, "Auto Close Brackets", "Automatically close brackets and quotes", cfg.auto_close_pairs);

    y += 8.0f * scale;
    draw_section("INTERFACE");
    draw_toggle(5030, "Show Statusbar", "Toggle bottom statusbar visibility", cfg.show_statusbar);
    draw_toggle(5031, "Show Explorer Sidebar", "Toggle workspace file tree", cfg.sidebar_visible);

    y += 10.0f * scale;
    float act_w = (modal.w - pad * 2.0f - 10.0f * scale) * 0.5f;
    Rect theme_btn{modal.x + pad, y, act_w, 30.0f * scale};
    Rect reset_btn{theme_btn.right() + 10.0f * scale, y, act_w, 30.0f * scale};

    auto htb = draw::hit_test(theme_btn, hit_blocked);
    if (htb.hovered) tooltips.register_hover(5040, theme_btn, "Open live color & syntax customizer", "Ctrl+T");
    draw::fill_rounded_rect(dl, theme_btn, (htb.hovered ? u.bg_active : u.bg_sidebar).with_alpha_f(a), 5.0f * scale);
    draw::stroke_rounded_rect(dl, theme_btn, u.border.with_alpha_f(a), 5.0f * scale, 1.0f);
    Vec2 tb_sz = draw::measure_text(ui_font, ui_sz, "Theme & Colors...");
    draw::text(dl, ui_font, ui_sz, theme_btn.x + (theme_btn.w - tb_sz.x) * 0.5f,
               theme_btn.y + (theme_btn.h - tb_sz.y) * 0.5f, u.text_primary.with_alpha_f(a), "Theme & Colors...");
    if (htb.clicked) {
        open_ = false;
        action.open_theme_panel = true;
    }

    auto hrb = draw::hit_test(reset_btn, hit_blocked);
    if (hrb.hovered) tooltips.register_hover(5041, reset_btn, "Restore default Alya configuration");
    draw::fill_rounded_rect(dl, reset_btn, (hrb.hovered ? u.bg_active : u.bg_sidebar).with_alpha_f(a), 5.0f * scale);
    draw::stroke_rounded_rect(dl, reset_btn, u.border.with_alpha_f(a), 5.0f * scale, 1.0f);
    Vec2 rb_sz = draw::measure_text(ui_font, ui_sz, "Reset Defaults");
    draw::text(dl, ui_font, ui_sz, reset_btn.x + (reset_btn.w - rb_sz.x) * 0.5f,
               reset_btn.y + (reset_btn.h - rb_sz.y) * 0.5f, u.text_secondary.with_alpha_f(a), "Reset Defaults");
    if (hrb.clicked) {
        std::string prev_ws = cfg.last_workspace;
        cfg = AppConfig{};
        cfg.last_workspace = std::move(prev_ws);
        action.changed = true;
        action.font_changed = true;
    }

    y += 30.0f * scale;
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
    return action;
}

}
