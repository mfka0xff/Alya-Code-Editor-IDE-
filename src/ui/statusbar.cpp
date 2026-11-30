#include "ui/statusbar.hpp"

#include "editor/document.hpp"
#include "ui/draw.hpp"

#include <cstdio>

namespace alya {

StatusbarAction Statusbar::render(ImDrawList* dl, ImFont* ui_font, Rect bounds,
                                  const AppConfig& cfg, float scale, const Document* doc,
                                  std::string_view status_msg, bool blocked) {
    StatusbarAction action{};
    const UiTheme& u = cfg.theme.ui;

    draw::fill_rect(dl, bounds, u.bg_statusbar);
    draw::line(dl, bounds.x, bounds.y, bounds.right(), bounds.y, u.border, 1.0f);

    float font_sz = 12.0f * scale;
    float cy  = bounds.y + bounds.h * 0.5f;
    float pad = 12.0f * scale;

    std::string left_text = "Alya";
    if (!status_msg.empty()) {
        left_text = std::string(status_msg);
    } else if (doc) {
        if (!doc->path().empty()) {
            left_text = doc->path().string();
        } else {
            left_text = doc->title();
        }
        if (doc->dirty()) left_text += "  [modified]";
    }

    Vec2 lsz = draw::measure_text(ui_font, font_sz, left_text);
    float right_limit = bounds.right() - 260.0f * scale;
    Rect left_clip{bounds.x + pad, bounds.y, std::max(40.0f, right_limit - (bounds.x + pad)), bounds.h};
    draw::text_clipped(dl, ui_font, font_sz, left_clip, bounds.x + pad, cy - lsz.y * 0.5f,
                       u.text_secondary, left_text);

    if (!doc) return action;

    LineCol lc = doc->cursor_line_col();
    char pos_buf[64]{};
    std::snprintf(pos_buf, sizeof(pos_buf), "Ln %zu, Col %zu", lc.line + 1, lc.col + 1);

    std::string_view eol  = doc->crlf() ? "CRLF" : "LF";
    std::string_view lang = language_name(doc->language());

    float rx = bounds.right() - pad;

    Vec2 lang_sz = draw::measure_text(ui_font, font_sz, lang);
    Rect lang_rect{rx - lang_sz.x - 12.0f * scale, bounds.y + 2.0f * scale,
                   lang_sz.x + 12.0f * scale, bounds.h - 4.0f * scale};
    auto lh = draw::hit_test(lang_rect, blocked);
    if (lh.hovered) {
        draw::fill_rounded_rect(dl, lang_rect, u.bg_hover, 3.0f * scale);
    }
    draw::text(dl, ui_font, font_sz, lang_rect.x + 6.0f * scale, cy - lang_sz.y * 0.5f,
               u.text_primary, lang);
    if (lh.clicked) action.cycle_language = true;

    rx = lang_rect.x - 14.0f * scale;
    Vec2 eol_sz = draw::measure_text(ui_font, font_sz, eol);
    rx -= eol_sz.x;
    draw::text(dl, ui_font, font_sz, rx, cy - eol_sz.y * 0.5f, u.text_secondary, eol);

    rx -= 16.0f * scale;
    std::string_view enc = "UTF-8";
    Vec2 enc_sz = draw::measure_text(ui_font, font_sz, enc);
    rx -= enc_sz.x;
    draw::text(dl, ui_font, font_sz, rx, cy - enc_sz.y * 0.5f, u.text_secondary, enc);

    rx -= 16.0f * scale;
    Vec2 pos_sz = draw::measure_text(ui_font, font_sz, pos_buf);
    rx -= pos_sz.x;
    draw::text(dl, ui_font, font_sz, rx, cy - pos_sz.y * 0.5f, u.text_primary, pos_buf);

    return action;
}

}
