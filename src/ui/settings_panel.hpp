#pragma once

#include "core/anim.hpp"
#include "core/config.hpp"
#include "core/types.hpp"

#include <imgui.h>

namespace alya {

class TooltipManager;

struct SettingsAction {
    bool changed = false;
    bool font_changed = false;
    bool open_theme_panel = false;
};

class SettingsPanel {
public:
    void toggle() { open_ = !open_; if (open_) just_opened_ = true; }
    void set_open(bool v) { if (v && !open_) just_opened_ = true; open_ = v; }
    bool is_open() const { return open_; }

    SettingsAction render(ImDrawList* dl, ImFont* ui_font, ImFont* small_font, Rect viewport,
                          AppConfig& cfg, float scale, float dt, bool blocked,
                          TooltipManager& tooltips, bool& out_animating);

private:
    bool open_ = false;
    bool just_opened_ = false;
    float content_h_ = 0.0f;
    SmoothFloat open_anim_{};
    SmoothFloat scroll_y_{};
};

}
