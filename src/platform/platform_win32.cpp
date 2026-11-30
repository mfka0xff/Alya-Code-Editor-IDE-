#include "platform/platform.hpp"

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <Windows.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <array>
#include <cstdlib>
#include <string>

namespace alya::platform {

namespace {

std::wstring to_wide(std::string_view utf8) {
    if (utf8.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), len);
    return out;
}

std::optional<std::filesystem::path> first_existing(std::initializer_list<const wchar_t*> candidates) {
    for (const wchar_t* p : candidates) {
        std::filesystem::path path(p);
        std::error_code ec;
        if (std::filesystem::exists(path, ec)) return path;
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> run_item_dialog(bool folder_mode) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool should_uninit = SUCCEEDED(hr);

    IFileOpenDialog* dialog = nullptr;
    hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dialog));
    std::optional<std::filesystem::path> result;

    if (SUCCEEDED(hr) && dialog) {
        DWORD opts = 0;
        if (SUCCEEDED(dialog->GetOptions(&opts))) {
            opts |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
            if (folder_mode) opts |= FOS_PICKFOLDERS;
            dialog->SetOptions(opts);
        }
        if (SUCCEEDED(dialog->Show(nullptr))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dialog->GetResult(&item)) && item) {
                PWSTR path_str = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path_str)) && path_str) {
                    result = std::filesystem::path(path_str);
                    CoTaskMemFree(path_str);
                }
                item->Release();
            }
        }
        dialog->Release();
    }

    if (should_uninit) CoUninitialize();
    return result;
}

struct WinPtyState {
    HPCON hpc = nullptr;
    HANDLE in_write = nullptr;
    HANDLE out_read = nullptr;
    HANDLE process = nullptr;
    HANDLE thread = nullptr;
    LPPROC_THREAD_ATTRIBUTE_LIST attr_list = nullptr;
};

}

std::optional<std::filesystem::path> open_file_dialog() {
    return run_item_dialog(false);
}

std::optional<std::filesystem::path> open_folder_dialog() {
    return run_item_dialog(true);
}

std::optional<std::filesystem::path> save_file_dialog(std::string_view default_name) {
    std::wstring wname = to_wide(default_name);
    std::array<wchar_t, 1024> buffer{};
    if (!wname.empty() && wname.size() < buffer.size()) {
        wname.copy(buffer.data(), wname.size());
    }

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFile = buffer.data();
    ofn.nMaxFile = static_cast<DWORD>(buffer.size());
    ofn.lpstrFilter = L"All Files\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

    if (GetSaveFileNameW(&ofn)) {
        return std::filesystem::path(buffer.data());
    }
    return std::nullopt;
}

std::filesystem::path config_directory() {
    PWSTR appdata = nullptr;
    std::filesystem::path base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata)) && appdata) {
        base = std::filesystem::path(appdata);
        CoTaskMemFree(appdata);
    } else {
        char* env = nullptr;
        size_t len = 0;
        if (_dupenv_s(&env, &len, "APPDATA") == 0 && env) {
            base = std::filesystem::path(env);
            std::free(env);
        } else {
            base = std::filesystem::current_path();
        }
    }
    std::filesystem::path dir = base / "Alya";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

std::optional<std::filesystem::path> find_mono_font() {
    return first_existing({
        L"C:\\Windows\\Fonts\\CascadiaMono.ttf",
        L"C:\\Windows\\Fonts\\CascadiaCode.ttf",
        L"C:\\Windows\\Fonts\\consola.ttf",
        L"C:\\Windows\\Fonts\\lucon.ttf"
    });
}

std::optional<std::filesystem::path> find_ui_font() {
    return first_existing({
        L"C:\\Windows\\Fonts\\segoeui.ttf",
        L"C:\\Windows\\Fonts\\arial.ttf"
    });
}

void configure_window(GLFWwindow* window) {
    HWND hwnd = glfwGetWin32Window(window);
    if (!hwnd) return;
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
    DWORD corner = 2;
    DwmSetWindowAttribute(hwnd, 33, &corner, sizeof(corner));
    MARGINS margins{1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &margins);
}

void set_clipboard(const std::string& text) {
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
    if (mem) {
        void* ptr = GlobalLock(mem);
        if (ptr) {
            std::memcpy(ptr, text.c_str(), text.size() + 1);
            GlobalUnlock(mem);
            SetClipboardData(CF_TEXT, mem);
        } else {
            GlobalFree(mem);
        }
    }
    CloseClipboard();
}

DirWatcher::~DirWatcher() {
    stop();
}

void DirWatcher::stop() {
    if (handle_) {
        FindCloseChangeNotification(static_cast<HANDLE>(handle_));
        handle_ = nullptr;
    }
}

void DirWatcher::watch(const std::filesystem::path& dir) {
    stop();
    if (dir.empty()) return;
    DWORD filter = FILE_NOTIFY_CHANGE_FILE_NAME |
                   FILE_NOTIFY_CHANGE_DIR_NAME |
                   FILE_NOTIFY_CHANGE_SIZE |
                   FILE_NOTIFY_CHANGE_LAST_WRITE;
    HANDLE h = FindFirstChangeNotificationW(dir.wstring().c_str(), TRUE, filter);
    if (h != INVALID_HANDLE_VALUE) {
        handle_ = static_cast<void*>(h);
    }
}

bool DirWatcher::poll_changed() {
    if (!handle_) return false;
    HANDLE h = static_cast<HANDLE>(handle_);
    bool changed = false;
    int guard = 0;
    while (guard < 8 && WaitForSingleObject(h, 0) == WAIT_OBJECT_0) {
        changed = true;
        if (!FindNextChangeNotification(h)) {
            stop();
            break;
        }
        ++guard;
    }
    return changed;
}

}
