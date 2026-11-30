#pragma once

#include "core/config.hpp"
#include "editor/document.hpp"
#include "editor/editor_view.hpp"
#include "platform/platform.hpp"
#include "ui/command_palette.hpp"
#include "ui/help_modal.hpp"
#include "ui/settings_panel.hpp"
#include "ui/sidebar.hpp"
#include "ui/statusbar.hpp"
#include "ui/tabs.hpp"
#include "ui/theme_panel.hpp"
#include "ui/titlebar.hpp"
#include "ui/tooltip.hpp"

#include <filesystem>
#include <imgui.h>
#include <memory>
#include <string>
#include <vector>

struct GLFWwindow;
typedef unsigned int GLuint;

namespace alya {

class Application {
public:
    bool init(int argc, char** argv);
    void run();
    void shutdown();

    void on_drop_paths(int count, const char** paths);

private:
    void load_fonts();
    void load_wordmark_texture();
    void handle_global_shortcuts(double time_sec);
    void handle_window_resize();
    void open_file(const std::filesystem::path& path);
    void open_folder(const std::filesystem::path& path);
    void new_untitled_file();
    void close_tab(int idx);
    void save_active(bool save_as);
    void set_status(std::string msg);
    Document* active_doc();

    GLFWwindow* window_    = nullptr;
    ImFont*     ui_font_   = nullptr;
    ImFont*     mono_font_ = nullptr;
    ImFont*     small_font_= nullptr;
    float       scale_     = 1.0f;
    GLuint      wordmark_tex_ = 0;

    AppConfig config_{};
    bool      config_dirty_ = false;

    std::vector<std::unique_ptr<Document>> docs_;
    int active_tab_       = -1;
    int untitled_counter_ = 1;

    Titlebar       titlebar_;
    Sidebar        sidebar_;
    Tabs           tabs_;
    EditorView     editor_view_;
    Statusbar      statusbar_;
    CommandPalette palette_;
    ThemePanel     theme_panel_;
    SettingsPanel  settings_panel_;
    HelpModal      help_modal_;
    TooltipManager tooltips_;

    std::string status_msg_;
    double      status_expire_ = 0.0;
    double      last_watch_check_ = 0.0;
    platform::DirWatcher dir_watcher_;

    int    resize_edge_   = 0;
    double resize_start_x_= 0.0;
    double resize_start_y_= 0.0;
    int    win_start_x_   = 0;
    int    win_start_y_   = 0;
    int    win_start_w_   = 0;
    int    win_start_h_   = 0;
};

}
