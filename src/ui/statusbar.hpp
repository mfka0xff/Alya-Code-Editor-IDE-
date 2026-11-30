#pragma once

#include "core/config.hpp"
#include "core/types.hpp"

#include <imgui.h>
#include <string_view>

namespace alya {

class Document;

struct StatusbarAction {
    bool cycle_language = false;
    bool open_theme     = false;
};

class Statusbar {
public:
    StatusbarAction render(ImDrawList* dl, ImFont* ui_font, Rect bounds,
                           const AppConfig& cfg, float scale, const Document* doc,
                           std::string_view status_msg, bool blocked);
};

}
