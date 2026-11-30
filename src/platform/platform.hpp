#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

struct GLFWwindow;

namespace alya::platform {

std::optional<std::filesystem::path> open_file_dialog();
std::optional<std::filesystem::path> open_folder_dialog();
std::optional<std::filesystem::path> save_file_dialog(std::string_view default_name);
std::filesystem::path config_directory();
std::optional<std::filesystem::path> find_mono_font();
std::optional<std::filesystem::path> find_ui_font();
void configure_window(GLFWwindow* window);
void set_clipboard(const std::string& text);

class DirWatcher {
public:
    DirWatcher() = default;
    ~DirWatcher();

    DirWatcher(const DirWatcher&) = delete;
    DirWatcher& operator=(const DirWatcher&) = delete;

    void watch(const std::filesystem::path& dir);
    void stop();
    bool poll_changed();

private:
    void* handle_ = nullptr;
    int fd_ = -1;
};

}
