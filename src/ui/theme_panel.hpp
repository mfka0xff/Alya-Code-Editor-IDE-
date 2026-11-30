#pragma once

#include "core/anim.hpp"
#include "core/config.hpp"
#include "core/types.hpp"

#include <imgui.h>

namespace alya {

struct ThemePanelAction {
    bool changed = false;
    bool closed  = false;
};

class ThemePanel {
public:
    void toggle()         { open_ = !open_; }
    void set_open(bool v) { open_ = v; }
    bool is_open() const  { return open_; }

    ThemePanelAction render(ImDrawList* dl, ImFont* ui_font, Rect viewport,
                            AppConfig& cfg, float scale, float dt,
                            bool blocked, bool& out_animating);

private:
    void sync_hsv_from_color(Color c);

    bool open_            = false;
    int tab_              = 0;
    int selected_ui_slot_ = 0;
    int selected_syn_slot_= 0;
    LanguageId selected_lang_ = LanguageId::Cpp;
    float hue_       = 0.0f;
    float sat_       = 0.0f;
    float val_       = 1.0f;
    bool dragging_sv_  = false;
    bool dragging_hue_ = false;
    bool hsv_init_     = false;
    SmoothFloat open_anim_{};
    SmoothFloat list_scroll_{};
};

}
