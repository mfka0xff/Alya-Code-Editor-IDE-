#include "ui/theme_panel.hpp"

#include "ui/draw.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace alya {

namespace {

struct SyntaxSlotMeta {
    const char* label;
    Color SyntaxColors::* member;
};

constexpr std::array<SyntaxSlotMeta, 10> kSyntaxSlots{{
    {"Plain Text",           &SyntaxColors::plain},
    {"Keyword",              &SyntaxColors::keyword},
    {"Control Flow",         &SyntaxColors::control},
    {"Type / Register",      &SyntaxColors::type},
    {"Function / Macro",     &SyntaxColors::function},
    {"String",               &SyntaxColors::string},
    {"Number",               &SyntaxColors::number},
    {"Comment",              &SyntaxColors::comment},
    {"Preprocessor / Directive", &SyntaxColors::preproc},
    {"Operator",             &SyntaxColors::op}
}};

void rgb_to_hsv(Color c, float& h, float& s, float& v) {
    ImGui::ColorConvertRGBtoHSV(
        static_cast<float>(c.r) / 255.0f,
        static_cast<float>(c.g) / 255.0f,
        static_cast<float>(c.b) / 255.0f,
        h, s, v);
}

Color hsv_to_rgb(float h, float s, float v, uint8_t alpha) {
    float r = 0.0f, g = 0.0f, b = 0.0f;
    ImGui::ColorConvertHSVtoRGB(h, s, v, r, g, b);
    return Color{
        static_cast<uint8_t>(std::clamp(r * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(g * 255.0f, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(b * 255.0f, 0.0f, 255.0f)),
        alpha
    };
}

}

void ThemePanel::sync_hsv_from_color(Color c) {
    rgb_to_hsv(c, hue_, sat_, val_);
    hsv_init_ = true;
}

ThemePanelAction ThemePanel::render(ImDrawList* dl, ImFont* ui_font, Rect viewport,
                                    AppConfig& cfg, float scale, float dt,
                                    bool blocked, bool& out_animating) {
    ThemePanelAction action{};
    Theme& theme = cfg.theme;

    open_anim_.target = open_ ? 1.0f : 0.0f;
    open_anim_.speed  = 20.0f;
    out_animating |= open_anim_.step(dt);

    if (!open_ && open_anim_.current < 0.02f) return action;

    const UiTheme& u = theme.ui;
    float panel_w = 310.0f * scale;
    float x = viewport.right() - panel_w * open_anim_.current;
    Rect panel{x, viewport.y, panel_w, viewport.h};

    draw::fill_rect(dl, panel, u.bg_panel);
    draw::line(dl, panel.x, panel.y, panel.x, panel.bottom(), u.border, 1.0f);

    dl->PushClipRect(ImVec2(panel.x, panel.y), ImVec2(panel.right(), panel.bottom()), true);

    float pad      = 14.0f * scale;
    float font_sz  = 13.0f * scale;
    float small_sz = 11.5f * scale;

    float y = panel.y + 12.0f * scale;
    draw::text(dl, ui_font, 14.5f * scale, panel.x + pad, y, u.text_primary, "Theme & Colors");

    Rect close_r{panel.right() - 32.0f * scale, y - 2.0f * scale, 22.0f * scale, 22.0f * scale};
    auto hc = draw::hit_test(close_r, blocked);
    if (hc.hovered) draw::fill_rounded_rect(dl, close_r, u.bg_hover, 4.0f * scale);
    draw::icon_close(dl, close_r.x + close_r.w * 0.5f, close_r.y + close_r.h * 0.5f,
                     9.0f * scale, hc.hovered ? u.text_primary : u.text_secondary);
    if (hc.clicked) { open_ = false; action.closed = true; }

    y += 28.0f * scale;

    float preset_w = (panel_w - pad * 2.0f - 12.0f * scale) / 3.0f;
    float preset_h = 24.0f * scale;
    const char* preset_names[3] = {"Obsidian", "Slate", "Mono"};
    for (int i = 0; i < 3; ++i) {
        Rect pr{panel.x + pad + static_cast<float>(i) * (preset_w + 6.0f * scale), y, preset_w, preset_h};
        auto hp = draw::hit_test(pr, blocked);
        draw::fill_rounded_rect(dl, pr, hp.hovered ? u.bg_active : u.bg_sidebar, 4.0f * scale);
        draw::stroke_rounded_rect(dl, pr, u.border, 4.0f * scale, 1.0f);
        Vec2 psz = draw::measure_text(ui_font, small_sz, preset_names[i]);
        draw::text(dl, ui_font, small_sz, pr.x + (pr.w - psz.x) * 0.5f,
                   pr.y + (pr.h - psz.y) * 0.5f, u.text_primary, preset_names[i]);
        if (hp.clicked) {
            if (i == 0)      theme = Theme::obsidian_default();
            else if (i == 1) theme = Theme::slate_gray();
            else             theme = Theme::monochrome();
            hsv_init_ = false;
            action.changed = true;
        }
    }

    y += preset_h + 10.0f * scale;

    float tab_w = (panel_w - pad * 2.0f - 6.0f * scale) * 0.5f;
    float tab_h = 26.0f * scale;
    const char* tab_names[2] = {"UI Surface", "Language Syntax"};
    for (int i = 0; i < 2; ++i) {
        Rect tr{panel.x + pad + static_cast<float>(i) * (tab_w + 6.0f * scale), y, tab_w, tab_h};
        auto ht = draw::hit_test(tr, blocked);
        bool active = (tab_ == i);
        draw::fill_rounded_rect(dl, tr, active ? u.bg_active : (ht.hovered ? u.bg_hover : u.bg_sidebar), 4.0f * scale);
        if (active) draw::stroke_rounded_rect(dl, tr, u.accent.with_alpha(120), 4.0f * scale, 1.0f);
        Vec2 tsz = draw::measure_text(ui_font, small_sz, tab_names[i]);
        draw::text(dl, ui_font, small_sz, tr.x + (tr.w - tsz.x) * 0.5f,
                   tr.y + (tr.h - tsz.y) * 0.5f, active ? u.text_primary : u.text_secondary, tab_names[i]);
        if (ht.clicked && tab_ != i) {
            tab_ = i;
            hsv_init_ = false;
            list_scroll_.snap(0.0f);
        }
    }

    y += tab_h + 10.0f * scale;

    if (tab_ == 1) {
        Rect lang_box{panel.x + pad, y, panel_w - pad * 2.0f, 26.0f * scale};
        auto hl = draw::hit_test(lang_box, blocked);
        draw::fill_rounded_rect(dl, lang_box, hl.hovered ? u.bg_hover : u.bg_sidebar, 4.0f * scale);
        draw::stroke_rounded_rect(dl, lang_box, u.border, 4.0f * scale, 1.0f);
        std::string_view lname = language_name(selected_lang_);
        std::string label = "Language: " + std::string(lname) + "  >";
        Vec2 lsz = draw::measure_text(ui_font, small_sz, label);
        draw::text(dl, ui_font, small_sz, lang_box.x + 10.0f * scale,
                   lang_box.y + (lang_box.h - lsz.y) * 0.5f, u.text_primary, label);
        if (hl.clicked) {
            size_t next = (static_cast<size_t>(selected_lang_) + 1) % static_cast<size_t>(LanguageId::Count);
            selected_lang_ = static_cast<LanguageId>(next);
            hsv_init_ = false;
        }
        y += lang_box.h + 10.0f * scale;
    }

    Color* target_color = nullptr;
    if (tab_ == 0) {
        const auto& fields = ui_color_fields();
        selected_ui_slot_ = std::clamp(selected_ui_slot_, 0, static_cast<int>(fields.size()) - 1);
        target_color = &(theme.ui.*(fields[static_cast<size_t>(selected_ui_slot_)].member));
    } else {
        selected_syn_slot_ = std::clamp(selected_syn_slot_, 0, static_cast<int>(kSyntaxSlots.size()) - 1);
        SyntaxColors& sc = theme.syntax_for(selected_lang_);
        target_color = &(sc.*(kSyntaxSlots[static_cast<size_t>(selected_syn_slot_)].member));
    }

    if (!hsv_init_ && target_color) sync_hsv_from_color(*target_color);

    float sv_size = panel_w - pad * 2.0f - 28.0f * scale;
    float sv_h    = 128.0f * scale;
    Rect sv_rect {panel.x + pad,              y, sv_size,       sv_h};
    Rect hue_rect{sv_rect.right() + 10.0f * scale, y, 18.0f * scale, sv_h};

    Color pure_hue = hsv_to_rgb(hue_, 1.0f, 1.0f, 255);
    dl->AddRectFilledMultiColor(
        ImVec2(sv_rect.x, sv_rect.y), ImVec2(sv_rect.right(), sv_rect.bottom()),
        Color::rgb(255, 255, 255).to_u32(), pure_hue.to_u32(),
        pure_hue.to_u32(), Color::rgb(255, 255, 255).to_u32());
    dl->AddRectFilledMultiColor(
        ImVec2(sv_rect.x, sv_rect.y), ImVec2(sv_rect.right(), sv_rect.bottom()),
        Color::rgb(0, 0, 0, 0).to_u32(), Color::rgb(0, 0, 0, 0).to_u32(),
        Color::rgb(0, 0, 0, 255).to_u32(), Color::rgb(0, 0, 0, 255).to_u32());
    draw::stroke_rect(dl, sv_rect, u.border, 1.0f);

    const std::array<Color, 7> hue_stops{
        Color::rgb(255, 0, 0), Color::rgb(255, 255, 0), Color::rgb(0, 255, 0),
        Color::rgb(0, 255, 255), Color::rgb(0, 0, 255), Color::rgb(255, 0, 255),
        Color::rgb(255, 0, 0)
    };
    float seg_h = hue_rect.h / 6.0f;
    for (int i = 0; i < 6; ++i) {
        dl->AddRectFilledMultiColor(
            ImVec2(hue_rect.x, hue_rect.y + static_cast<float>(i) * seg_h),
            ImVec2(hue_rect.right(), hue_rect.y + static_cast<float>(i + 1) * seg_h),
            hue_stops[static_cast<size_t>(i)].to_u32(),
            hue_stops[static_cast<size_t>(i)].to_u32(),
            hue_stops[static_cast<size_t>(i + 1)].to_u32(),
            hue_stops[static_cast<size_t>(i + 1)].to_u32());
    }
    draw::stroke_rect(dl, hue_rect, u.border, 1.0f);

    ImGuiIO& io = ImGui::GetIO();
    auto hsv_hit  = draw::hit_test(sv_rect, blocked);
    auto hhue_hit = draw::hit_test(hue_rect, blocked);
    if (hsv_hit.clicked)  dragging_sv_  = true;
    if (hhue_hit.clicked) dragging_hue_ = true;
    if (!io.MouseDown[0]) { dragging_sv_ = false; dragging_hue_ = false; }

    if (dragging_sv_ && target_color) {
        sat_ = std::clamp((io.MousePos.x - sv_rect.x) / sv_rect.w, 0.0f, 1.0f);
        val_ = std::clamp(1.0f - (io.MousePos.y - sv_rect.y) / sv_rect.h, 0.0f, 1.0f);
        *target_color = hsv_to_rgb(hue_, sat_, val_, target_color->a);
        action.changed = true;
    }
    if (dragging_hue_ && target_color) {
        hue_ = std::clamp((io.MousePos.y - hue_rect.y) / hue_rect.h, 0.0f, 0.999f);
        *target_color = hsv_to_rgb(hue_, sat_, val_, target_color->a);
        action.changed = true;
    }

    float kx = sv_rect.x + sat_ * sv_rect.w;
    float ky = sv_rect.y + (1.0f - val_) * sv_rect.h;
    dl->AddCircle(ImVec2(kx, ky), 5.0f * scale, Color::rgb(255, 255, 255).to_u32(), 16, 1.5f);
    dl->AddCircle(ImVec2(kx, ky), 6.2f * scale, Color::rgb(0, 0, 0).to_u32(), 16, 1.0f);

    float hy = hue_rect.y + hue_ * hue_rect.h;
    draw::line(dl, hue_rect.x - 2.0f, hy, hue_rect.right() + 2.0f, hy, Color::rgb(255, 255, 255), 2.0f);

    y += sv_h + 10.0f * scale;

    if (target_color) {
        Rect swatch{panel.x + pad, y, 22.0f * scale, 22.0f * scale};
        draw::fill_rounded_rect(dl, swatch, *target_color, 4.0f * scale);
        draw::stroke_rounded_rect(dl, swatch, u.border, 4.0f * scale, 1.0f);
        std::string hex = target_color->to_hex();
        Vec2 hsz = draw::measure_text(ui_font, font_sz, hex);
        draw::text(dl, ui_font, font_sz, swatch.right() + 10.0f * scale,
                   swatch.y + (swatch.h - hsz.y) * 0.5f, u.text_primary, hex);
    }

    y += 30.0f * scale;
    draw::line(dl, panel.x, y, panel.right(), y, u.border, 1.0f);
    y += 6.0f * scale;

    Rect list_rect{panel.x, y, panel_w, std::max(40.0f, panel.bottom() - y - 8.0f * scale)};
    size_t count = (tab_ == 0) ? ui_color_fields().size() : kSyntaxSlots.size();
    float row_h  = 26.0f * scale;
    float max_scroll = std::max(0.0f, static_cast<float>(count) * row_h - list_rect.h);
    if (!blocked && list_rect.contains(io.MousePos.x, io.MousePos.y) && io.MouseWheel != 0.0f) {
        list_scroll_.target = std::clamp(list_scroll_.target - io.MouseWheel * 36.0f * scale, 0.0f, max_scroll);
    }
    list_scroll_.target = std::clamp(list_scroll_.target, 0.0f, max_scroll);
    list_scroll_.speed  = 20.0f;
    out_animating |= list_scroll_.step(dt);

    dl->PushClipRect(ImVec2(list_rect.x, list_rect.y), ImVec2(list_rect.right(), list_rect.bottom()), true);

    for (size_t i = 0; i < count; ++i) {
        float ry = list_rect.y + static_cast<float>(i) * row_h - list_scroll_.current;
        if (ry + row_h < list_rect.y || ry > list_rect.bottom()) continue;
        Rect row{list_rect.x + 8.0f * scale, ry, list_rect.w - 16.0f * scale, row_h - 2.0f * scale};
        auto hr = draw::hit_test(row, blocked || !list_rect.contains(io.MousePos.x, io.MousePos.y));
        bool selected = (tab_ == 0) ? (static_cast<int>(i) == selected_ui_slot_)
                                    : (static_cast<int>(i) == selected_syn_slot_);

        if (selected)       draw::fill_rounded_rect(dl, row, u.bg_active, 4.0f * scale);
        else if (hr.hovered) draw::fill_rounded_rect(dl, row, u.bg_hover,  4.0f * scale);

        const char* label = (tab_ == 0) ? ui_color_fields()[i].label : kSyntaxSlots[i].label;
        Color col = (tab_ == 0)
            ? (theme.ui.*(ui_color_fields()[i].member))
            : (theme.syntax_for(selected_lang_).*(kSyntaxSlots[i].member));

        Rect chip{row.x + 8.0f * scale, row.y + (row.h - 14.0f * scale) * 0.5f, 14.0f * scale, 14.0f * scale};
        draw::fill_rounded_rect(dl, chip, col, 3.0f * scale);
        draw::stroke_rounded_rect(dl, chip, u.border, 3.0f * scale, 1.0f);

        Vec2 lsz = draw::measure_text(ui_font, small_sz, label);
        draw::text(dl, ui_font, small_sz, chip.right() + 10.0f * scale,
                   row.y + (row.h - lsz.y) * 0.5f,
                   selected ? u.text_primary : u.text_secondary, label);

        if (hr.clicked) {
            if (tab_ == 0) selected_ui_slot_  = static_cast<int>(i);
            else           selected_syn_slot_ = static_cast<int>(i);
            sync_hsv_from_color(col);
        }
    }

    dl->PopClipRect();
    dl->PopClipRect();
    return action;
}

}
