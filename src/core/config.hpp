#pragma once

#include "theme/theme.hpp"

#include <string>

namespace alya {

struct AppConfig {
    float font_size = 15.0f;
    float line_height = 1.44f;
    float sidebar_width = 250.0f;
    bool sidebar_visible = true;
    bool animations_enabled = true;
    float animation_speed = 1.0f;
    bool caret_blink = true;
    bool smooth_scroll = true;
    bool show_line_numbers = true;
    bool highlight_active_line = true;
    bool auto_indent = true;
    bool auto_close_pairs = true;
    bool show_statusbar = true;
    int tab_size = 4;
    Theme theme = Theme::obsidian_default();
    std::string last_workspace;
};

AppConfig load_config();
bool save_config(const AppConfig& cfg);

}
