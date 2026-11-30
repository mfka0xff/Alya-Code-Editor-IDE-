#pragma once

#include "core/anim.hpp"
#include "core/config.hpp"
#include "core/types.hpp"
#include "ui/tooltip.hpp"

#include <imgui.h>
#include <string_view>

struct GLFWwindow;
typedef unsigned int GLuint;

namespace alya {

struct TitlebarAction {
    bool toggle_sidebar       = false;
    bool open_command_palette = false;
    bool open_file            = false;
    bool open_folder          = false;
    bool toggle_theme_panel   = false;
    bool new_file             = false;
    bool open_settings        = false;
    bool open_help            = false;
};

class Titlebar {
public:
    void set_wordmark_tex(GLuint tex, int w, int h) {
        wordmark_tex_ = tex;
        wm_w_ = w;
        wm_h_ = h;
    }

    TitlebarAction render(ImDrawList* dl, GLFWwindow* window, ImFont* ui_font,
                          Rect bounds, const AppConfig& cfg, float scale, float dt,
                          std::string_view workspace_name,
                          bool sidebar_open, bool theme_open, bool settings_open,
                          bool blocked, TooltipManager& tooltips, bool& out_animating);

private:
    SmoothColor hover_new_{};
    SmoothColor hover_open_{};
    SmoothColor hover_folder_{};
    SmoothColor hover_sidebar_{};
    SmoothColor hover_theme_{};
    SmoothColor hover_search_{};
    SmoothColor hover_settings_{};
    SmoothColor hover_help_{};
    SmoothColor hover_min_{};
    SmoothColor hover_max_{};
    SmoothColor hover_close_{};
    bool initialized_ = false;
    bool dragging_ = false;
    float grab_x_ = 0.0f;
    float grab_y_ = 0.0f;
    GLuint wordmark_tex_ = 0;
    int wm_w_ = 83;
    int wm_h_ = 52;
};

}
