#include "ui/tabs.hpp"

#include "editor/document.hpp"
#include "ui/draw.hpp"

#include <algorithm>
#include <vector>

namespace alya {

TabsAction Tabs::render(ImDrawList* dl, ImFont* ui_font, Rect bounds,
                        const std::vector<std::unique_ptr<Document>>& docs,
                        int active_idx, const AppConfig& cfg, float scale,
                        float dt, bool blocked, bool& out_animating) {
    TabsAction action{};
    const UiTheme& u = cfg.theme.ui;

    draw::fill_rect(dl, bounds, u.bg_titlebar);
    draw::line(dl, bounds.x, bounds.bottom() - 1.0f, bounds.right(), bounds.bottom() - 1.0f, u.border, 1.0f);

    float font_sz   = 13.0f * scale;
    float tab_pad_x = 12.0f * scale;
    float close_sz  = 14.0f * scale;
    float add_w     = 30.0f * scale;

    float total_w = 0.0f;
    std::vector<float> widths(docs.size(), 0.0f);
    for (size_t i = 0; i < docs.size(); ++i) {
        Vec2 tsz = draw::measure_text(ui_font, font_sz, docs[i]->title());
        float w = std::clamp(tsz.x + tab_pad_x * 2.0f + close_sz + 8.0f * scale,
                             96.0f * scale, 210.0f * scale);
        widths[i] = w;
        total_w += w;
    }

    float max_scroll = std::max(0.0f, total_w + add_w - bounds.w);
    ImGuiIO& io = ImGui::GetIO();
    if (!blocked && bounds.contains(io.MousePos.x, io.MousePos.y) && io.MouseWheel != 0.0f) {
        scroll_x_.target = std::clamp(scroll_x_.target - io.MouseWheel * 42.0f * scale, 0.0f, max_scroll);
    }
    scroll_x_.target = std::clamp(scroll_x_.target, 0.0f, max_scroll);
    scroll_x_.speed  = 18.0f;
    out_animating |= scroll_x_.step(dt);

    dl->PushClipRect(ImVec2(bounds.x, bounds.y), ImVec2(bounds.right(), bounds.bottom()), true);

    float x = bounds.x - scroll_x_.current;
    float active_target_x = 0.0f;
    float active_target_w = 0.0f;
    bool  found_active    = false;

    for (size_t i = 0; i < docs.size(); ++i) {
        float w = widths[i];
        Rect tab_rect{x, bounds.y, w, bounds.h - 1.0f};
        bool is_active = static_cast<int>(i) == active_idx;

        if (is_active) {
            active_target_x = tab_rect.x;
            active_target_w = tab_rect.w;
            found_active    = true;
        }

        auto h = draw::hit_test(tab_rect, blocked);
        Color bg = is_active ? u.bg_editor : (h.hovered ? u.bg_hover : u.bg_titlebar);
        draw::fill_rect(dl, tab_rect, bg);
        draw::line(dl, tab_rect.right() - 1.0f, tab_rect.y + 6.0f * scale,
                   tab_rect.right() - 1.0f, tab_rect.bottom() - 6.0f * scale, u.border.with_alpha(150), 1.0f);

        Rect close_rect{tab_rect.right() - close_sz - 7.0f * scale,
                        tab_rect.y + (tab_rect.h - close_sz) * 0.5f,
                        close_sz, close_sz};
        auto hc = draw::hit_test(close_rect, blocked);

        float text_clip_w = std::max(20.0f, close_rect.x - (tab_rect.x + tab_pad_x) - 4.0f * scale);
        Rect text_clip{tab_rect.x + tab_pad_x, tab_rect.y, text_clip_w, tab_rect.h};
        Vec2 tsz = draw::measure_text(ui_font, font_sz, docs[i]->title());
        Color tc = is_active ? u.text_primary : (h.hovered ? u.text_primary : u.text_secondary);
        draw::text_clipped(dl, ui_font, font_sz, text_clip,
                           tab_rect.x + tab_pad_x,
                           tab_rect.y + (tab_rect.h - tsz.y) * 0.5f,
                           tc, docs[i]->title());

        float ccx = close_rect.x + close_rect.w * 0.5f;
        float ccy = close_rect.y + close_rect.h * 0.5f;
        if (docs[i]->dirty() && !hc.hovered) {
            draw::circle_filled(dl, ccx, ccy, 3.2f * scale, u.dirty_dot);
        } else if (h.hovered || is_active) {
            if (hc.hovered) {
                draw::fill_rounded_rect(dl, close_rect, u.bg_active, 3.0f * scale);
            }
            draw::icon_close(dl, ccx, ccy, 8.5f * scale, hc.hovered ? u.text_primary : u.text_secondary);
        }

        if (hc.clicked) {
            action.close_index = static_cast<int>(i);
        } else if (h.clicked) {
            action.select_index = static_cast<int>(i);
        } else if (h.hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
            action.close_index = static_cast<int>(i);
        }

        x += w;
    }

    Rect add_rect{x + 4.0f * scale, bounds.y + 5.0f * scale,
                  bounds.h - 11.0f * scale, bounds.h - 11.0f * scale};
    auto ha = draw::hit_test(add_rect, blocked);
    if (ha.hovered) {
        draw::fill_rounded_rect(dl, add_rect, u.bg_hover, 4.0f * scale);
    }
    draw::icon_plus(dl, add_rect.x + add_rect.w * 0.5f, add_rect.y + add_rect.h * 0.5f,
                    10.5f * scale, ha.hovered ? u.text_primary : u.text_secondary);
    if (ha.clicked) action.new_tab = true;

    if (found_active) {
        if (!has_indicator_) {
            indicator_x_.snap(active_target_x);
            indicator_w_.snap(active_target_w);
            has_indicator_ = true;
        } else {
            indicator_x_.target = active_target_x;
            indicator_w_.target = active_target_w;
        }
        indicator_x_.speed = 22.0f;
        indicator_w_.speed = 22.0f;
        out_animating |= indicator_x_.step(dt);
        out_animating |= indicator_w_.step(dt);

        Rect bar{indicator_x_.current, bounds.bottom() - 2.0f, indicator_w_.current, 2.0f};
        draw::fill_rect(dl, bar, u.accent);
    } else {
        has_indicator_ = false;
    }

    dl->PopClipRect();
    return action;
}

}
