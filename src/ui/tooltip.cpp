#include "ui/tooltip.hpp"

#include "ui/draw.hpp"

#include <algorithm>

namespace alya {

void TooltipManager::begin_frame() {
    frame_id_ = 0;
    active_this_frame_ = false;
}

void TooltipManager::register_hover(uint64_t id, Rect anchor, std::string_view text, std::string_view shortcut) {
    frame_id_ = id;
    active_this_frame_ = true;
    anchor_ = anchor;
    text_ = std::string(text);
    shortcut_ = std::string(shortcut);
}

void TooltipManager::render(ImDrawList* dl, ImFont* font, Rect viewport, const Theme& theme,
                            float scale, float dt, bool anim_enabled, bool& out_animating) {
    if (!active_this_frame_ || frame_id_ == 0) {
        current_id_ = 0;
        hover_time_ = 0.0f;
        alpha_.target = 0.0f;
        if (!anim_enabled) {
            alpha_.snap(0.0f);
        } else {
            alpha_.speed = 24.0f;
            out_animating |= alpha_.step(dt);
        }
        return;
    }

    if (frame_id_ != current_id_) {
        current_id_ = frame_id_;
        hover_time_ = 0.0f;
        alpha_.snap(0.0f);
    } else {
        hover_time_ += dt;
    }

    bool ready = hover_time_ >= 1.0f;
    alpha_.target = ready ? 1.0f : 0.0f;
    if (!anim_enabled) {
        alpha_.snap(alpha_.target);
    } else {
        alpha_.speed = 18.0f;
        out_animating |= alpha_.step(dt);
    }

    if (alpha_.current < 0.02f) {
        return;
    }

    const UiTheme& u = theme.ui;
    float a = alpha_.current;
    float fsz = font->FontSize;
    float pad_x = 10.0f * scale;
    float pad_y = 6.0f * scale;

    Vec2 tsz = draw::measure_text(font, fsz, text_);
    float total_w = tsz.x + pad_x * 2.0f;
    Vec2 ssz{};
    float gap = 8.0f * scale;
    float badge_pad = 6.0f * scale;
    if (!shortcut_.empty()) {
        ssz = draw::measure_text(font, fsz, shortcut_);
        total_w += gap + ssz.x + badge_pad * 2.0f;
    }
    float total_h = tsz.y + pad_y * 2.0f;

    float tx = anchor_.x + (anchor_.w - total_w) * 0.5f;
    tx = std::clamp(tx, viewport.x + 6.0f * scale, std::max(viewport.x + 6.0f * scale, viewport.right() - total_w - 6.0f * scale));
    float ty = anchor_.bottom() + 6.0f * scale;
    if (ty + total_h > viewport.bottom() - 6.0f * scale) {
        ty = std::max(viewport.y + 6.0f * scale, anchor_.y - total_h - 6.0f * scale);
    }

    Rect box{tx, ty, total_w, total_h};
    draw::fill_rounded_rect(dl, Rect{box.x + 1.0f, box.y + 2.0f, box.w, box.h},
                            Color::rgb(0, 0, 0, static_cast<uint8_t>(110.0f * a)), 5.0f * scale);
    draw::fill_rounded_rect(dl, box, u.bg_panel.with_alpha_f(a), 5.0f * scale);
    draw::stroke_rounded_rect(dl, box, u.border.with_alpha_f(a), 5.0f * scale, 1.0f);

    float cy = box.y + box.h * 0.5f;
    draw::text(dl, font, fsz, box.x + pad_x, cy - tsz.y * 0.5f, u.text_primary.with_alpha_f(a), text_);

    if (!shortcut_.empty()) {
        float bx = box.x + pad_x + tsz.x + gap;
        float bh = ssz.y + 4.0f * scale;
        Rect badge{bx, cy - bh * 0.5f, ssz.x + badge_pad * 2.0f, bh};
        draw::fill_rounded_rect(dl, badge, u.bg_active.with_alpha_f(a), 3.0f * scale);
        draw::stroke_rounded_rect(dl, badge, u.border.with_alpha_f(a), 3.0f * scale, 1.0f);
        draw::text(dl, font, fsz, badge.x + badge_pad, cy - ssz.y * 0.5f,
                   u.text_secondary.with_alpha_f(a), shortcut_);
    }
}

}
