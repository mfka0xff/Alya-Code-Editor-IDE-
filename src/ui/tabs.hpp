#pragma once

#include "core/anim.hpp"
#include "core/config.hpp"
#include "core/types.hpp"

#include <imgui.h>
#include <memory>
#include <vector>

namespace alya {

class Document;

struct TabsAction {
    int select_index = -1;
    int close_index  = -1;
    bool new_tab     = false;
};

class Tabs {
public:
    TabsAction render(ImDrawList* dl, ImFont* ui_font, Rect bounds,
                      const std::vector<std::unique_ptr<Document>>& docs,
                      int active_idx, const AppConfig& cfg, float scale,
                      float dt, bool blocked, bool& out_animating);

private:
    SmoothFloat indicator_x_{};
    SmoothFloat indicator_w_{};
    SmoothFloat scroll_x_{};
    bool has_indicator_ = false;
};

}
