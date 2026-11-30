#include "app/application.hpp"

#include "assets/logo_data.hpp"
#include "platform/platform.hpp"

#include <GLFW/glfw3.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#include <algorithm>
#include <cmath>

namespace alya {

namespace {

Application* g_app_instance = nullptr;

void glfw_drop_cb(GLFWwindow*, int count, const char** paths) {
    if (g_app_instance) g_app_instance->on_drop_paths(count, paths);
}

int hit_resize_edge(float mx, float my, float w, float h, float border) {
    int edge = 0;
    if      (mx < border)         edge |= 1;
    else if (mx >= w - border)    edge |= 2;
    if      (my < border)         edge |= 4;
    else if (my >= h - border)    edge |= 8;
    return edge;
}

GLuint create_rgba_texture(const uint8_t* data, int w, int h) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

}

bool Application::init(int argc, char** argv) {
    if (!glfwInit()) return false;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);

    window_ = glfwCreateWindow(1280, 820, "Alya", nullptr, nullptr);
    if (!window_) { glfwTerminate(); return false; }

    glfwSetWindowSizeLimits(window_, 640, 420, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);

    platform::configure_window(window_);

    g_app_instance = this;
    glfwSetDropCallback(window_, glfw_drop_cb);

    float sx = 1.0f, sy = 1.0f;
    glfwGetWindowContentScale(window_, &sx, &sy);
    scale_ = std::max(1.0f, sx);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    config_ = load_config();
    load_fonts();
    load_wordmark_texture();

    GLFWimage icon{};
    icon.width  = assets::kAppIconSize;
    icon.height = assets::kAppIconSize;
    icon.pixels = const_cast<unsigned char*>(assets::kAppIconRgba.data());
    glfwSetWindowIcon(window_, 1, &icon);

    if (argc > 1) {
        std::filesystem::path arg_path(argv[1]);
        std::error_code ec;
        if (std::filesystem::is_directory(arg_path, ec)) {
            open_folder(arg_path);
        } else if (std::filesystem::is_regular_file(arg_path, ec)) {
            open_file(arg_path);
            if (arg_path.has_parent_path()) open_folder(arg_path.parent_path());
        }
    } else if (!config_.last_workspace.empty()) {
        std::filesystem::path prev(config_.last_workspace);
        std::error_code ec;
        if (std::filesystem::is_directory(prev, ec)) {
            sidebar_.set_root(prev);
            dir_watcher_.watch(prev);
        }
    }

    if (docs_.empty()) new_untitled_file();

    return true;
}

void Application::load_fonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    static const ImWchar kGlyphRanges[] = { 0x0020, 0x017F, 0 };

    if (auto ui_path = platform::find_ui_font()) {
        ui_font_ = io.Fonts->AddFontFromFileTTF(ui_path->string().c_str(),
                                                 config_.font_size * scale_, &cfg, kGlyphRanges);
        small_font_ = io.Fonts->AddFontFromFileTTF(ui_path->string().c_str(),
                                                    std::max(10.0f, config_.font_size - 2.0f) * scale_, &cfg, kGlyphRanges);
    }
    if (!ui_font_) ui_font_ = io.Fonts->AddFontDefault(&cfg);
    if (!small_font_) {
        ImFontConfig cfg2;
        cfg2.OversampleH = 2;
        cfg2.OversampleV = 2;
        cfg2.SizePixels  = std::max(10.0f, config_.font_size - 2.0f) * scale_;
        small_font_ = io.Fonts->AddFontDefault(&cfg2);
    }

    if (auto mono_path = platform::find_mono_font()) {
        mono_font_ = io.Fonts->AddFontFromFileTTF(mono_path->string().c_str(),
                                                   config_.font_size * scale_, &cfg, kGlyphRanges);
    }
    if (!mono_font_) mono_font_ = ui_font_;

    io.Fonts->Build();
    ImGui_ImplOpenGL3_CreateFontsTexture();
}

void Application::load_wordmark_texture() {
    wordmark_tex_ = create_rgba_texture(assets::kWordmarkRgba.data(), assets::kWordmarkWidth, assets::kWordmarkHeight);
    titlebar_.set_wordmark_tex(wordmark_tex_, assets::kWordmarkWidth, assets::kWordmarkHeight);
}

void Application::on_drop_paths(int count, const char** paths) {
    for (int i = 0; i < count; ++i) {
        std::filesystem::path p(paths[i]);
        std::error_code ec;
        if      (std::filesystem::is_directory(p, ec))   open_folder(p);
        else if (std::filesystem::is_regular_file(p, ec)) open_file(p);
    }
}

Document* Application::active_doc() {
    if (active_tab_ < 0 || active_tab_ >= static_cast<int>(docs_.size())) return nullptr;
    return docs_[static_cast<size_t>(active_tab_)].get();
}

void Application::set_status(std::string msg) {
    status_msg_    = std::move(msg);
    status_expire_ = glfwGetTime() + 3.0;
}

void Application::open_file(const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::path canonical = std::filesystem::weakly_canonical(path, ec);
    if (canonical.empty()) canonical = path;

    for (size_t i = 0; i < docs_.size(); ++i) {
        if (!docs_[i]->path().empty()) {
            std::filesystem::path existing = std::filesystem::weakly_canonical(docs_[i]->path(), ec);
            if (existing == canonical || docs_[i]->path() == path) {
                active_tab_ = static_cast<int>(i);
                return;
            }
        }
    }

    auto doc = std::make_unique<Document>();
    if (!doc->load_from_file(path)) {
        set_status("Failed to open: " + path.filename().string());
        return;
    }

    if (docs_.size() == 1 && docs_[0]->path().empty() &&
        !docs_[0]->dirty() && docs_[0]->buffer().size() == 0) {
        docs_[0] = std::move(doc);
        active_tab_ = 0;
    } else {
        docs_.push_back(std::move(doc));
        active_tab_ = static_cast<int>(docs_.size()) - 1;
    }
    editor_view_.reset_scroll();
}

void Application::open_folder(const std::filesystem::path& path) {
    sidebar_.set_root(path);
    dir_watcher_.watch(path);
    config_.last_workspace = path.string();
    config_.sidebar_visible = true;
    config_dirty_ = true;
}

void Application::new_untitled_file() {
    auto doc = std::make_unique<Document>();
    doc->set_untitled_name("untitled-" + std::to_string(untitled_counter_++));
    docs_.push_back(std::move(doc));
    active_tab_ = static_cast<int>(docs_.size()) - 1;
    editor_view_.reset_scroll();
}

void Application::close_tab(int idx) {
    if (idx < 0 || idx >= static_cast<int>(docs_.size())) return;
    docs_.erase(docs_.begin() + idx);
    if (docs_.empty()) {
        active_tab_ = -1;
    } else if (active_tab_ >= static_cast<int>(docs_.size())) {
        active_tab_ = static_cast<int>(docs_.size()) - 1;
    } else if (idx < active_tab_) {
        --active_tab_;
    }
}

void Application::save_active(bool save_as) {
    Document* doc = active_doc();
    if (!doc) return;
    if (!save_as && !doc->path().empty()) {
        if (doc->save()) set_status("Saved " + doc->title());
        else             set_status("Save failed");
        return;
    }
    if (auto p = platform::save_file_dialog(doc->title())) {
        if (doc->save_as(*p)) {
            set_status("Saved " + doc->title());
            if (!sidebar_.root_path().empty()) sidebar_.refresh();
        } else {
            set_status("Save failed");
        }
    }
}

void Application::handle_window_resize() {
    if (glfwGetWindowAttrib(window_, GLFW_MAXIMIZED) == GLFW_TRUE) {
        resize_edge_ = 0;
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    int ww = 0, wh = 0;
    glfwGetWindowSize(window_, &ww, &wh);

    float border = 6.0f * scale_;
    if (resize_edge_ == 0) {
        int edge = hit_resize_edge(io.MousePos.x, io.MousePos.y,
                                   static_cast<float>(ww), static_cast<float>(wh), border);
        if (edge == 1 || edge == 2)   ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        else if (edge == 4 || edge == 8)   ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
        else if (edge == 5 || edge == 10)  ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
        else if (edge == 6 || edge == 9)   ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNESW);

        if (edge != 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            resize_edge_ = edge;
            int wx = 0, wy = 0;
            glfwGetWindowPos(window_, &wx, &wy);
            double cx = 0.0, cy = 0.0;
            glfwGetCursorPos(window_, &cx, &cy);
            resize_start_x_ = static_cast<double>(wx) + cx;
            resize_start_y_ = static_cast<double>(wy) + cy;
            win_start_x_ = wx; win_start_y_ = wy;
            win_start_w_ = ww; win_start_h_ = wh;
        }
    } else {
        if (io.MouseDown[0]) {
            int wx = 0, wy = 0;
            glfwGetWindowPos(window_, &wx, &wy);
            double cx = 0.0, cy = 0.0;
            glfwGetCursorPos(window_, &cx, &cy);
            double sx = static_cast<double>(wx) + cx;
            double sy = static_cast<double>(wy) + cy;
            int dx = static_cast<int>(sx - resize_start_x_);
            int dy = static_cast<int>(sy - resize_start_y_);

            int nx = win_start_x_, ny = win_start_y_;
            int nw = win_start_w_, nh = win_start_h_;

            if (resize_edge_ & 1) { int c = std::max(640, win_start_w_ - dx); nx = win_start_x_ + (win_start_w_ - c); nw = c; }
            if (resize_edge_ & 2) { nw = std::max(640, win_start_w_ + dx); }
            if (resize_edge_ & 4) { int c = std::max(420, win_start_h_ - dy); ny = win_start_y_ + (win_start_h_ - c); nh = c; }
            if (resize_edge_ & 8) { nh = std::max(420, win_start_h_ + dy); }
            glfwSetWindowPos(window_, nx, ny);
            glfwSetWindowSize(window_, nw, nh);
        } else {
            resize_edge_ = 0;
        }
    }
}

void Application::handle_global_shortcuts(double time_sec) {
    if (sidebar_.is_typing()) return;
    ImGuiIO& io = ImGui::GetIO();
    bool ctrl  = io.KeyCtrl && !io.KeyAlt && !ImGui::IsKeyDown(ImGuiKey_RightAlt);
    bool shift = io.KeyShift;

    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_P, false)) {
        palette_.open(shift ? PaletteMode::Commands : PaletteMode::Files, time_sec);
    } else if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) {
        help_modal_.toggle();
    } else if (ImGui::IsKeyPressed(ImGuiKey_F2, false)) {
        Document* doc = active_doc();
        if (doc && !doc->path().empty()) {
            if (sidebar_.root_path().empty() && doc->path().has_parent_path()) {
                open_folder(doc->path().parent_path());
            }
            if (sidebar_.begin_rename(doc->path(), time_sec)) {
                config_.sidebar_visible = true;
                config_dirty_ = true;
            } else {
                save_active(true);
            }
        } else if (doc) {
            save_active(true);
        }
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Comma, false)) {
        settings_panel_.toggle();
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_B, false)) {
        config_.sidebar_visible = !config_.sidebar_visible;
        config_dirty_ = true;
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_T, false)) {
        theme_panel_.toggle();
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_N, false)) {
        new_untitled_file();
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_W, false)) {
        if (active_tab_ >= 0) close_tab(active_tab_);
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_O, false)) {
        if (auto p = platform::open_file_dialog()) open_file(*p);
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_K, false)) {
        if (auto p = platform::open_folder_dialog()) open_folder(*p);
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_F, false)) {
        if (Document* doc = active_doc()) {
            if (editor_view_.find_open() && editor_view_.find_focused()) editor_view_.close_find();
            else editor_view_.open_find(doc, time_sec);
        }
    } else if (ctrl && (ImGui::IsKeyPressed(ImGuiKey_Equal, true) ||
                        ImGui::IsKeyPressed(ImGuiKey_KeypadAdd, true))) {
        config_.font_size = std::min(28.0f, config_.font_size + 1.0f);
        config_dirty_ = true;
    } else if (ctrl && (ImGui::IsKeyPressed(ImGuiKey_Minus, true) ||
                        ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract, true))) {
        config_.font_size = std::max(10.0f, config_.font_size - 1.0f);
        config_dirty_ = true;
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Tab, false) && !docs_.empty()) {
        int count = static_cast<int>(docs_.size());
        active_tab_ = shift ? ((active_tab_ - 1 + count) % count)
                            : ((active_tab_ + 1) % count);
    } else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
        save_active(shift);
    }
}

void Application::run() {
    double last_time = glfwGetTime();

    while (!glfwWindowShouldClose(window_)) {
        glfwWaitEventsTimeout(0.032);

        double now = glfwGetTime();
        float dt   = static_cast<float>(std::clamp(now - last_time, 0.0001, 0.05));
        last_time  = now;

        if (!status_msg_.empty() && now > status_expire_) status_msg_.clear();

        bool dir_changed = dir_watcher_.poll_changed();
        if (dir_changed || (now - last_watch_check_) >= 0.25) {
            last_watch_check_ = now;
            if (dir_changed && !sidebar_.root_path().empty() && !sidebar_.is_typing()) {
                sidebar_.refresh();
            }
            for (auto& d : docs_) {
                if (d->reload_if_changed_externally()) {
                    set_status("Reloaded " + d->title());
                }
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        handle_window_resize();
        handle_global_shortcuts(now);

        tooltips_.begin_frame();

        ImGuiIO& io = ImGui::GetIO();
        float w = io.DisplaySize.x;
        float h = io.DisplaySize.y;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();

        bool animating        = false;
        bool palette_blocking = palette_.is_open();
        bool resizing_block   = resize_edge_ != 0;
        bool any_modal        = palette_blocking || settings_panel_.is_open() || help_modal_.is_open();

        float title_h  = 38.0f * scale_;
        float status_h = config_.show_statusbar ? 24.0f * scale_ : 0.0f;
        float tab_h    = 34.0f * scale_;

        Rect title_rect {0.0f, 0.0f, w, title_h};
        Rect status_rect{0.0f, h - status_h, w, status_h};
        Rect body_rect  {0.0f, title_h, w, std::max(40.0f, h - title_h - status_h)};

        auto tb_act = titlebar_.render(
            dl, window_, ui_font_, title_rect, config_, scale_, dt,
            sidebar_.workspace_name(), config_.sidebar_visible,
            theme_panel_.is_open(), settings_panel_.is_open(),
            any_modal || resizing_block, tooltips_, animating);

        if (tb_act.toggle_sidebar)     { config_.sidebar_visible = !config_.sidebar_visible; config_dirty_ = true; }
        if (tb_act.open_command_palette) palette_.open(PaletteMode::Files, now);
        if (tb_act.open_file)          { if (auto p = platform::open_file_dialog())   open_file(*p);   }
        if (tb_act.open_folder)        { if (auto p = platform::open_folder_dialog()) open_folder(*p); }
        if (tb_act.toggle_theme_panel) theme_panel_.toggle();
        if (tb_act.new_file)           new_untitled_file();
        if (tb_act.open_settings)      settings_panel_.toggle();
        if (tb_act.open_help)          help_modal_.toggle();

        float sb_w = sidebar_.animated_width(config_, scale_, dt, animating);
        Rect sidebar_rect{body_rect.x, body_rect.y, sb_w, body_rect.h};
        Rect right_rect  {body_rect.x + sb_w, body_rect.y, std::max(40.0f, body_rect.w - sb_w), body_rect.h};

        Document* doc = active_doc();
        std::filesystem::path active_path = doc ? doc->path() : std::filesystem::path{};
        float prev_sb_cfg_w = config_.sidebar_width;
        auto sb_act = sidebar_.render(
            dl, ui_font_, small_font_, sidebar_rect, config_, scale_, dt, now,
            active_path, config_.sidebar_width,
            any_modal || resizing_block, tooltips_, animating);
        if (std::abs(config_.sidebar_width - prev_sb_cfg_w) > 0.5f) config_dirty_ = true;
        if (sb_act.open_file)            open_file(*sb_act.open_file);
        if (sb_act.renamed_from && sb_act.renamed_to) {
            std::error_code ec;
            std::filesystem::path canon_old = std::filesystem::weakly_canonical(*sb_act.renamed_from, ec);
            for (auto& d : docs_) {
                if (!d->path().empty()) {
                    std::filesystem::path canon_d = std::filesystem::weakly_canonical(d->path(), ec);
                    if (d->path() == *sb_act.renamed_from || (!canon_old.empty() && canon_d == canon_old)) {
                        d->rename_path(*sb_act.renamed_to);
                    }
                }
            }
        }
        if (sb_act.open_folder_requested) {
            if (auto p = platform::open_folder_dialog()) open_folder(*p);
        }
        if (!sb_act.status_message.empty()) set_status(sb_act.status_message);

        float tabs_top  = right_rect.y;
        float editor_h  = std::max(20.0f, right_rect.h - tab_h);
        Rect tabs_rect  {right_rect.x, tabs_top, right_rect.w, tab_h};
        Rect editor_rect{right_rect.x, tabs_top + tab_h, right_rect.w, editor_h};

        auto tabs_act = tabs_.render(
            dl, ui_font_, tabs_rect, docs_, active_tab_, config_,
            scale_, dt, any_modal || resizing_block, animating);
        if (tabs_act.select_index >= 0) active_tab_ = tabs_act.select_index;
        if (tabs_act.close_index  >= 0) close_tab(tabs_act.close_index);
        if (tabs_act.new_tab)           new_untitled_file();

        doc = active_doc();
        bool theme_block = theme_panel_.is_open() && io.MousePos.x >= w - 310.0f * scale_;
        auto ed_act = editor_view_.render(
            dl, mono_font_, ui_font_, editor_rect, doc, config_,
            scale_, dt, now, any_modal || resizing_block || theme_block || sidebar_.is_typing(),
            tooltips_, animating);
        if (ed_act.request_save)    save_active(false);
        if (ed_act.request_save_as) save_active(true);

        if (config_.show_statusbar && status_h > 0.0f) {
            auto st_act = statusbar_.render(
                dl, ui_font_, status_rect, config_, scale_, doc,
                status_msg_, any_modal || resizing_block);
            if (st_act.cycle_language && doc) {
                size_t next = (static_cast<size_t>(doc->language()) + 1) %
                              static_cast<size_t>(LanguageId::Count);
                doc->set_language(static_cast<LanguageId>(next));
            }
        }

        auto tp_act = theme_panel_.render(
            dl, ui_font_, body_rect, config_, scale_, dt,
            any_modal || resizing_block, animating);
        if (tp_act.changed) config_dirty_ = true;

        auto settings_act = settings_panel_.render(
            dl, ui_font_, small_font_, Rect{0.0f, 0.0f, w, h}, config_, scale_, dt,
            palette_blocking || resizing_block, tooltips_, animating);
        if (settings_act.changed)       config_dirty_ = true;
        if (settings_act.font_changed)  load_fonts();
        if (settings_act.open_theme_panel) theme_panel_.set_open(true);

        help_modal_.render(
            dl, ui_font_, small_font_, Rect{0.0f, 0.0f, w, h}, config_, scale_, dt,
            palette_blocking || resizing_block, tooltips_, animating);

        auto pal_act = palette_.render(
            dl, ui_font_, small_font_, Rect{0.0f, 0.0f, w, h}, config_, scale_, dt, now,
            sidebar_.root_path(), sidebar_.indexed_files(), animating);
        if (pal_act.open_file) open_file(*pal_act.open_file);
        switch (pal_act.command) {
            case PaletteCommandId::NewFile:        new_untitled_file(); break;
            case PaletteCommandId::OpenFile:       if (auto p = platform::open_file_dialog())   open_file(*p);   break;
            case PaletteCommandId::OpenFolder:     if (auto p = platform::open_folder_dialog()) open_folder(*p); break;
            case PaletteCommandId::SaveFile:       save_active(false); break;
            case PaletteCommandId::SaveFileAs:     save_active(true);  break;
            case PaletteCommandId::ToggleSidebar:  config_.sidebar_visible  = !config_.sidebar_visible;  config_dirty_ = true; break;
            case PaletteCommandId::ToggleSettings: settings_panel_.toggle(); break;
            case PaletteCommandId::ToggleThemePanel: theme_panel_.toggle(); break;
            case PaletteCommandId::ToggleHelp:     help_modal_.toggle(); break;
            case PaletteCommandId::PresetObsidian: config_.theme = Theme::obsidian_default(); config_dirty_ = true; break;
            case PaletteCommandId::PresetSlate:    config_.theme = Theme::slate_gray();       config_dirty_ = true; break;
            case PaletteCommandId::PresetMonochrome: config_.theme = Theme::monochrome();     config_dirty_ = true; break;
            case PaletteCommandId::FontIncrease:   config_.font_size = std::min(28.0f, config_.font_size + 1.0f); config_dirty_ = true; break;
            case PaletteCommandId::FontDecrease:   config_.font_size = std::max(10.0f, config_.font_size - 1.0f); config_dirty_ = true; break;
            default: break;
        }

        dl->AddRect(ImVec2(0.0f, 0.0f), ImVec2(w, h), config_.theme.ui.border.to_u32(), 0.0f, 0, 1.0f);

        tooltips_.render(dl, ui_font_, Rect{0.0f, 0.0f, w, h}, config_.theme,
                         scale_, dt, config_.animations_enabled, animating);

        if (config_dirty_ && !io.MouseDown[0]) {
            save_config(config_);
            config_dirty_ = false;
        }

        if (animating) glfwPostEmptyEvent();

        ImGui::Render();
        int fb_w = 0, fb_h = 0;
        glfwGetFramebufferSize(window_, &fb_w, &fb_h);
        glViewport(0, 0, fb_w, fb_h);
        const Color& bg = config_.theme.ui.bg_editor;
        glClearColor(static_cast<float>(bg.r) / 255.0f,
                     static_cast<float>(bg.g) / 255.0f,
                     static_cast<float>(bg.b) / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window_);
    }

    if (config_dirty_) save_config(config_);
}

void Application::shutdown() {
    dir_watcher_.stop();
    if (wordmark_tex_) glDeleteTextures(1, &wordmark_tex_);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    if (window_) { glfwDestroyWindow(window_); window_ = nullptr; }
    glfwTerminate();
}

}
