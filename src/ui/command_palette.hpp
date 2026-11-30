#pragma once

#include "core/anim.hpp"
#include "core/config.hpp"
#include "core/types.hpp"
#include "theme/theme.hpp"
#include "ui/text_input.hpp"

#include <filesystem>
#include <imgui.h>
#include <optional>
#include <vector>

namespace alya {

enum class PaletteMode : uint8_t {
    Files,
    Commands
};

enum class PaletteCommandId : uint8_t {
    None = 0,
    NewFile,
    OpenFile,
    OpenFolder,
    SaveFile,
    SaveFileAs,
    ToggleSidebar,
    ToggleSettings,
    ToggleThemePanel,
    ToggleHelp,
    PresetObsidian,
    PresetSlate,
    PresetMonochrome,
    FontIncrease,
    FontDecrease
};

struct PaletteAction {
    std::optional<std::filesystem::path> open_file;
    PaletteCommandId command = PaletteCommandId::None;
};

class CommandPalette {
public:
    void open(PaletteMode mode, double time_sec);
    void close();
    bool is_open() const { return open_; }

    PaletteAction render(ImDrawList* dl, ImFont* ui_font, ImFont* small_font, Rect viewport,
                         const AppConfig& cfg, float scale, float dt, double time_sec,
                         const std::filesystem::path& workspace_root,
                         const std::vector<std::filesystem::path>& files,
                         bool& out_animating);

private:
    bool open_ = false;
    bool just_opened_ = false;
    PaletteMode mode_ = PaletteMode::Files;
    TextInputState input_;
    int selected_ = 0;
    SmoothFloat open_anim_{};
};

}
