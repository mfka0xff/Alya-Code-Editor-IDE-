#pragma once

#include "core/anim.hpp"
#include "core/types.hpp"
#include "theme/theme.hpp"

#include <cstdint>
#include <imgui.h>
#include <string>
#include <string_view>

namespace alya {

class TooltipManager {
public:
    void begin_frame();
    void register_hover(uint64_t id, Rect anchor, std::string_view text, std::string_view shortcut = {});
    void render(ImDrawList* dl, ImFont* font, Rect viewport, const Theme& theme,
                float scale, float dt, bool anim_enabled, bool& out_animating);

    bool waiting() const { return active_this_frame_ && hover_time_ < 1.05f; }

private:
    uint64_t current_id_ = 0;
    uint64_t frame_id_ = 0;
    bool active_this_frame_ = false;
    float hover_time_ = 0.0f;
    Rect anchor_{};
    std::string text_;
    std::string shortcut_;
    SmoothFloat alpha_{};
};

}
