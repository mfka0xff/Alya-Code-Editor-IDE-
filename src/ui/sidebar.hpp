#pragma once

#include "core/anim.hpp"
#include "core/config.hpp"
#include "core/types.hpp"
#include "ui/text_input.hpp"

#include <filesystem>
#include <imgui.h>
#include <optional>
#include <string>
#include <vector>

namespace alya {

class TooltipManager;

struct FileNode {
    std::filesystem::path path;
    std::string name;
    bool is_dir = false;
    bool expanded = false;
    bool loaded = false;
    std::vector<FileNode> children;
};

struct SidebarAction {
    std::optional<std::filesystem::path> open_file;
    std::optional<std::filesystem::path> renamed_from;
    std::optional<std::filesystem::path> renamed_to;
    bool open_folder_requested = false;
    std::string status_message;
};

class Sidebar {
public:
    void set_root(const std::filesystem::path& root_path);
    void refresh();
    void collapse_all();
    void begin_new_file(double time_sec);
    void begin_new_folder(double time_sec);
    bool begin_rename(const std::filesystem::path& target, double time_sec);

    const std::filesystem::path& root_path() const { return root_path_; }
    std::string workspace_name() const;
    const std::vector<std::filesystem::path>& indexed_files() const { return indexed_files_; }
    bool is_typing() const { return create_mode_ != InlineCreateMode::None || edit_mode_ != InlineEditMode::None || ctx_open_; }

    float animated_width(const AppConfig& cfg, float scale, float dt, bool& out_animating);
    SidebarAction render(ImDrawList* dl, ImFont* ui_font, ImFont* small_font, Rect bounds,
                         const AppConfig& cfg, float scale, float dt, double time_sec,
                         const std::filesystem::path& active_file,
                         float& in_out_width, bool blocked,
                         TooltipManager& tooltips, bool& out_animating);

private:
    enum class InlineCreateMode : uint8_t {
        None = 0,
        File,
        Folder
    };

    enum class InlineEditMode : uint8_t {
        None = 0,
        Rename
    };

    enum class CtxMenuItem : uint8_t {
        None = 0,
        NewFile,
        NewFolder,
        Rename,
        Duplicate,
        CopyPath,
        Delete
    };

    void load_children(FileNode& node);
    void rebuild_index(const std::filesystem::path& dir, int depth);
    void collapse_recursive(FileNode& node);
    FileNode* find_node_mut(FileNode& node, const std::filesystem::path& target);

    std::filesystem::path root_path_;
    std::filesystem::path selected_dir_;
    FileNode root_node_;
    std::vector<std::filesystem::path> indexed_files_;
    SmoothFloat width_anim_{};
    SmoothFloat scroll_y_{};
    bool width_init_ = false;
    bool resizing_ = false;
    bool root_expanded_ = true;
    InlineCreateMode create_mode_ = InlineCreateMode::None;
    std::filesystem::path create_parent_;
    TextInputState create_input_;

    bool ctx_open_ = false;
    std::filesystem::path ctx_target_;
    bool ctx_target_is_dir_ = false;
    ImVec2 ctx_pos_{};

    InlineEditMode edit_mode_ = InlineEditMode::None;
    bool scroll_to_edit_ = false;
    std::filesystem::path edit_target_;
    TextInputState edit_input_;
};

}
