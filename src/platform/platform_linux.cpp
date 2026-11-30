#include "platform/platform.hpp"

#include <GLFW/glfw3.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <signal.h>
#include <string>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace alya::platform {

namespace {

std::optional<std::filesystem::path> run_pipe(const std::string& cmd) {
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return std::nullopt;
    std::string output;
    std::array<char, 512> buffer{};
    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe)) {
        output += buffer.data();
    }
    int rc = pclose(pipe);
    while (!output.empty() && (output.back() == '\n' || output.back() == '\r')) {
        output.pop_back();
    }
    if (rc != 0 || output.empty()) return std::nullopt;
    return std::filesystem::path(output);
}

std::optional<std::filesystem::path> first_existing(std::initializer_list<const char*> candidates) {
    for (const char* p : candidates) {
        std::filesystem::path path(p);
        std::error_code ec;
        if (std::filesystem::exists(path, ec)) return path;
    }
    return std::nullopt;
}

struct LinuxPtyState {
    int master_fd = -1;
    pid_t pid = -1;
};

}

std::optional<std::filesystem::path> open_file_dialog() {
    if (auto p = run_pipe("zenity --file-selection 2>/dev/null")) return p;
    return run_pipe("kdialog --getopenfilename 2>/dev/null");
}

std::optional<std::filesystem::path> open_folder_dialog() {
    if (auto p = run_pipe("zenity --file-selection --directory 2>/dev/null")) return p;
    return run_pipe("kdialog --getexistingdirectory 2>/dev/null");
}

std::optional<std::filesystem::path> save_file_dialog(std::string_view default_name) {
    std::string name(default_name);
    if (auto p = run_pipe("zenity --file-selection --save --confirm-overwrite --filename=\"" + name + "\" 2>/dev/null")) {
        return p;
    }
    return run_pipe("kdialog --getsavefilename \"" + name + "\" 2>/dev/null");
}

std::filesystem::path config_directory() {
    std::filesystem::path base;
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME")) {
        base = std::filesystem::path(xdg);
    } else if (const char* home = std::getenv("HOME")) {
        base = std::filesystem::path(home) / ".config";
    } else {
        base = std::filesystem::current_path();
    }
    std::filesystem::path dir = base / "Alya";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

std::optional<std::filesystem::path> find_mono_font() {
    return first_existing({
        "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
        "/usr/share/fonts/liberation-mono/LiberationMono-Regular.ttf"
    });
}

std::optional<std::filesystem::path> find_ui_font() {
    return first_existing({
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf"
    });
}

void configure_window(GLFWwindow*) {
}

void set_clipboard(const std::string& text) {
    glfwSetClipboardString(nullptr, text.c_str());
}

DirWatcher::~DirWatcher() {
    stop();
}

void DirWatcher::stop() {
    if (fd_ >= 0) {
        close(fd_);
        fd_ = -1;
    }
}

void DirWatcher::watch(const std::filesystem::path& dir) {
    stop();
    if (dir.empty()) return;
    int fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (fd < 0) return;
    int wd = inotify_add_watch(fd, dir.c_str(), IN_MODIFY | IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO | IN_CLOSE_WRITE);
    if (wd < 0) {
        close(fd);
        return;
    }
    fd_ = fd;
}

bool DirWatcher::poll_changed() {
    if (fd_ < 0) return false;
    char buf[4096];
    bool changed = false;
    while (true) {
        ssize_t n = read(fd_, buf, sizeof(buf));
        if (n > 0) {
            changed = true;
        } else {
            break;
        }
    }
    return changed;
}

}
