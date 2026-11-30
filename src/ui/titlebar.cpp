#include "ui/titlebar.hpp"

#include "ui/draw.hpp"

#include <GLFW/glfw3.h>
#include <cmath>

namespace alya {

TitlebarAction Titlebar::render(ImDrawList* dl, GLFWwindow* window, ImFont* ui_font,
                                Rect bounds, const AppConfig& cfg, float scale, float dt,
                                std::string_view workspace_name,
                                bool sidebar_open, bool theme_open, bool settings_open,
                                bool blocked, TooltipManager& tooltips, bool& out_animating) {
    TitlebarAction action{};
    const UiTheme& u = cfg.theme.ui;

    if (!initialized_) {
        hover_new_.snap(u.bg_titlebar);
        hover_open_.snap(u.bg_titlebar);
        hover_folder_.snap(u.bg_titlebar);
        hover_sidebar_.snap(u.bg_titlebar);
        hover_theme_.snap(u.bg_titlebar);
        hover_search_.snap(u.bg_panel);
        hover_settings_.snap(u.bg_titlebar);
        hover_help_.snap(u.bg_titlebar);
        hover_min_.snap(u.bg_titlebar);
        hover_max_.snap(u.bg_titlebar);
        hover_close_.snap(u.bg_titlebar);
        initialized_ = true;
    }

    draw::fill_rect(dl, bounds, u.bg_titlebar);
    draw::line(dl, bounds.x, bounds.bottom() - 1.0f, bounds.right(), bounds.bottom() - 1.0f, u.border, 1.0f);

    float ui_size = 13.5f * scale;
    float pad     = 10.0f * scale;
    float cy      = bounds.y + bounds.h * 0.5f;

    float cur_x = bounds.x + pad;

    if (wordmark_tex_ != 0) {
        float wm_draw_h = 28.0f * scale;
        float wm_draw_w = wm_draw_h * (static_cast<float>(wm_w_) / static_cast<float>(wm_h_));
        float wm_y = cy - wm_draw_h * 0.5f;
        dl->AddImage(reinterpret_cast<ImTextureID>(static_cast<uintptr_t>(wordmark_tex_)),
                     ImVec2(std::round(cur_x), std::round(wm_y)),
                     ImVec2(std::round(cur_x + wm_draw_w), std::round(wm_y + wm_draw_h)));
        cur_x += wm_draw_w + 8.0f * scale;
    } else {
        Vec2 title_sz = draw::measure_text(ui_font, ui_size + 1.0f * scale, "Alya");
        draw::text(dl, ui_font, ui_size + 1.0f * scale, cur_x,
                   cy - title_sz.y * 0.5f, u.text_primary, "Alya");
        cur_x += title_sz.x + 10.0f * scale;
    }

    float icon_btn_w = 30.0f * scale;
    float icon_btn_h = 24.0f * scale;
    float icon_y     = cy - icon_btn_h * 0.5f;

    float win_btn_w = 42.0f * scale;
    float right_edge = bounds.right();

    Rect close_rect  {right_edge - win_btn_w,                       bounds.y, win_btn_w,   bounds.h - 1.0f};
    Rect max_rect    {close_rect.x - win_btn_w,                     bounds.y, win_btn_w,   bounds.h - 1.0f};
    Rect min_rect    {max_rect.x - win_btn_w,                       bounds.y, win_btn_w,   bounds.h - 1.0f};
    Rect theme_rect  {min_rect.x - icon_btn_w - 8.0f * scale,       icon_y,   icon_btn_w, icon_btn_h};
    Rect sidebar_rect{theme_rect.x   - icon_btn_w - 4.0f * scale,   icon_y,   icon_btn_w, icon_btn_h};
    Rect folder_rect {sidebar_rect.x - icon_btn_w - 4.0f * scale,   icon_y,   icon_btn_w, icon_btn_h};
    Rect open_rect   {folder_rect.x  - icon_btn_w - 4.0f * scale,   icon_y,   icon_btn_w, icon_btn_h};
    Rect new_rect    {open_rect.x    - icon_btn_w - 4.0f * scale,   icon_y,   icon_btn_w, icon_btn_h};

    bool any_btn_hovered = false;

    Rect help_rect{cur_x, icon_y, icon_btn_w, icon_btn_h};
    cur_x += icon_btn_w + 6.0f * scale;

    if (!workspace_name.empty()) {
        Vec2 ws_sz = draw::measure_text(ui_font, ui_size - 1.5f * scale, workspace_name);
        float pill_w = ws_sz.x + 16.0f * scale;
        float pill_h = 20.0f * scale;
        Rect pill{cur_x, cy - pill_h * 0.5f, pill_w, pill_h};
        draw::fill_rounded_rect(dl, pill, u.bg_panel, 4.0f * scale);
        draw::stroke_rounded_rect(dl, pill, u.border, 4.0f * scale, 1.0f);
        draw::text(dl, ui_font, ui_size - 1.5f * scale,
                   pill.x + 8.0f * scale, cy - ws_sz.y * 0.5f, u.text_secondary, workspace_name);
        cur_x += pill_w + 10.0f * scale;
    }

    float search_avail = new_rect.x - cur_x - 24.0f * scale - icon_btn_w - 6.0f * scale;
    float search_w = std::min(320.0f * scale, std::max(100.0f * scale, search_avail));
    float search_h = 24.0f * scale;
    float search_center_x = (cur_x + new_rect.x) * 0.5f;
    float search_x = search_center_x - search_w * 0.5f;
    if (search_x < cur_x + 4.0f * scale) search_x = cur_x + 4.0f * scale;
    if (search_x + search_w > new_rect.x - icon_btn_w - 14.0f * scale)
        search_w = std::max(0.0f, new_rect.x - icon_btn_w - 14.0f * scale - search_x);

    Rect search_rect    {search_x, cy - search_h * 0.5f, search_w, search_h};
    Rect settings_b_rect{search_rect.x - icon_btn_w - 6.0f * scale, icon_y, icon_btn_w, icon_btn_h};

    auto render_tool_btn = [&](uint64_t tid, Rect r, SmoothColor& anim, bool active,
                               std::string_view tip, std::string_view shortcut, auto draw_glyph) {
        auto h = draw::hit_test(r, blocked);
        any_btn_hovered |= h.hovered;
        Color target = active ? u.bg_active : (h.hovered ? u.bg_hover : u.bg_titlebar);
        out_animating |= anim.step(dt, target);
        draw::fill_rounded_rect(dl, r, anim.current, 5.0f * scale);
        if (active) draw::stroke_rounded_rect(dl, r, u.border, 5.0f * scale, 1.0f);
        Color gc = (h.hovered || active) ? u.text_primary : u.text_secondary;
        draw_glyph(r.x + r.w * 0.5f, r.y + r.h * 0.5f, gc);
        if (h.hovered) tooltips.register_hover(tid, r, tip, shortcut);
        return h.clicked;
    };

    if (render_tool_btn(0xAB01u, help_rect, hover_help_, false, "Open Guide & Shortcuts", "F1",
            [&](float x, float y, Color c) {
            Vec2 qsz = draw::measure_text(ui_font, ui_size, "?");
            draw::text(dl, ui_font, ui_size, x - qsz.x * 0.5f, y - qsz.y * 0.5f, c, "?");
        })) {
        action.open_help = true;
    }

    if (render_tool_btn(0xAB02u, settings_b_rect, hover_settings_, settings_open, "Alya Settings", "Ctrl+,",
            [&](float x, float y, Color c) {
            draw::icon_settings(dl, x, y, 12.0f * scale, c);
        })) {
        action.open_settings = true;
    }

    if (search_rect.w >= 80.0f * scale) {
        auto sh = draw::hit_test(search_rect, blocked);
        any_btn_hovered |= sh.hovered;
        out_animating |= hover_search_.step(dt, sh.hovered ? u.bg_hover : u.bg_panel);
        draw::fill_rounded_rect(dl, search_rect, hover_search_.current, 5.0f * scale);
        draw::stroke_rounded_rect(dl, search_rect, sh.hovered ? u.accent.with_alpha(120) : u.border, 5.0f * scale, 1.0f);
        draw::icon_search(dl, search_rect.x + 14.0f * scale, cy, 11.0f * scale, u.text_muted);

        std::string_view hint = "Alya  Ctrl+P";
        Vec2 hsz = draw::measure_text(ui_font, ui_size - 1.5f * scale, hint);
        draw::text_clipped(dl, ui_font, ui_size - 1.5f * scale, search_rect,
                           search_rect.x + 26.0f * scale, cy - hsz.y * 0.5f, u.text_muted, hint);
        if (sh.hovered) tooltips.register_hover(0xAB0Cu, search_rect, "Search Files & Commands", "Ctrl+P");
        if (sh.clicked) action.open_command_palette = true;
    }

    if (render_tool_btn(0xAB03u, new_rect, hover_new_, false, "New File", "Ctrl+N",
            [&](float x, float y, Color c) {
            draw::icon_plus(dl, x, y, 12.0f * scale, c);
        })) {
        action.new_file = true;
    }

    if (render_tool_btn(0xAB04u, open_rect, hover_open_, false, "Open File", "Ctrl+O",
            [&](float x, float y, Color c) {
            draw::icon_file(dl, x, y, 13.0f * scale, c);
        })) {
        action.open_file = true;
    }

    if (render_tool_btn(0xAB05u, folder_rect, hover_folder_, false, "Open Folder", "Ctrl+K",
            [&](float x, float y, Color c) {
            draw::icon_folder(dl, x, y, 13.0f * scale, false, c);
        })) {
        action.open_folder = true;
    }

    if (render_tool_btn(0xAB06u, sidebar_rect, hover_sidebar_, sidebar_open, "Toggle Sidebar", "Ctrl+B",
            [&](float x, float y, Color c) {
            draw::icon_sidebar(dl, x, y, 13.0f * scale, c);
        })) {
        action.toggle_sidebar = true;
    }

    if (render_tool_btn(0xAB07u, theme_rect, hover_theme_, theme_open, "Theme & Colors", "Ctrl+T",
            [&](float x, float y, Color c) {
            draw::icon_palette(dl, x, y, 13.0f * scale, c);
        })) {
        action.toggle_theme_panel = true;
    }

    auto hmin = draw::hit_test(min_rect, blocked);
    auto hmax = draw::hit_test(max_rect, blocked);
    auto hcls = draw::hit_test(close_rect, blocked);
    any_btn_hovered |= hmin.hovered || hmax.hovered || hcls.hovered;

    out_animating |= hover_min_.step(dt, hmin.hovered ? u.bg_hover : u.bg_titlebar);
    out_animating |= hover_max_.step(dt, hmax.hovered ? u.bg_hover : u.bg_titlebar);
    out_animating |= hover_close_.step(dt, hcls.hovered ? Color::rgb(196, 43, 43) : u.bg_titlebar);

    draw::fill_rect(dl, min_rect, hover_min_.current);
    draw::icon_minimize(dl, min_rect.x + min_rect.w * 0.5f, cy, 11.0f * scale,
                        hmin.hovered ? u.text_primary : u.text_secondary);

    bool is_max = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) == GLFW_TRUE;
    draw::fill_rect(dl, max_rect, hover_max_.current);
    draw::icon_maximize(dl, max_rect.x + max_rect.w * 0.5f, cy, 11.0f * scale, is_max,
                        hmax.hovered ? u.text_primary : u.text_secondary);

    draw::fill_rect(dl, close_rect, hover_close_.current);
    draw::icon_close(dl, close_rect.x + close_rect.w * 0.5f, cy, 11.0f * scale,
                     hcls.hovered ? Color::rgb(255, 255, 255) : u.text_secondary);

    if (hmin.hovered) tooltips.register_hover(0xAB09u, min_rect, "Minimize", {});
    if (hmax.hovered) tooltips.register_hover(0xAB0Au, max_rect, is_max ? "Restore" : "Maximize", {});
    if (hcls.hovered) tooltips.register_hover(0xAB0Bu, close_rect, "Close", "Alt+F4");

    if (hmin.clicked) glfwIconifyWindow(window);
    if (hmax.clicked) {
        if (is_max) glfwRestoreWindow(window);
        else        glfwMaximizeWindow(window);
    }
    if (hcls.clicked) glfwSetWindowShouldClose(window, GLFW_TRUE);

    ImGuiIO& io = ImGui::GetIO();
    if (!blocked && !any_btn_hovered && bounds.contains(io.MousePos.x, io.MousePos.y)) {
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            if (is_max) glfwRestoreWindow(window);
            else        glfwMaximizeWindow(window);
            dragging_ = false;
        } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !is_max) {
            dragging_ = true;
            grab_x_   = io.MousePos.x;
            grab_y_   = io.MousePos.y;
        }
    }

    if (dragging_) {
        if (io.MouseDown[0]) {
            int wx = 0, wy = 0;
            glfwGetWindowPos(window, &wx, &wy);
            int nx = wx + static_cast<int>(io.MousePos.x - grab_x_);
            int ny = wy + static_cast<int>(io.MousePos.y - grab_y_);
            glfwSetWindowPos(window, nx, ny);
        } else {
            dragging_ = false;
        }
    }

    return action;
}

}
