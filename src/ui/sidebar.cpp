#include "ui/sidebar.hpp"

#include "platform/platform.hpp"
#include "ui/draw.hpp"
#include "ui/tooltip.hpp"

#include <algorithm>
#include <fstream>
#include <functional>
#include <unordered_set>

namespace alya {

namespace {

struct FlatEntry {
    FileNode* node = nullptr;
    int depth = 0;
};

void flatten_tree(FileNode& node, int depth, std::vector<FlatEntry>& out) {
    for (auto& child : node.children) {
        out.push_back(FlatEntry{&child, depth});
        if (child.is_dir && child.expanded) {
            flatten_tree(child, depth + 1, out);
        }
    }
}

bool should_skip_dir(const std::string& name) {
    return name == ".git" || name == "build" || name == "out" ||
           name == "node_modules" || name == "target" || name == ".vs";
}

void collect_expanded(const FileNode& node, std::unordered_set<std::string>& out) {
    if (node.is_dir && node.expanded && !node.path.empty()) {
        out.insert(node.path.string());
    }
    for (const auto& c : node.children) {
        if (c.is_dir && c.expanded) {
            collect_expanded(c, out);
        }
    }
}

void restore_expanded(FileNode& node, const std::unordered_set<std::string>& expanded,
                      const std::function<void(FileNode&)>& loader) {
    for (auto& c : node.children) {
        if (c.is_dir && expanded.count(c.path.string()) > 0) {
            c.expanded = true;
            loader(c);
            restore_expanded(c, expanded, loader);
        }
    }
}

}

void Sidebar::set_root(const std::filesystem::path& root_path) {
    root_path_ = root_path;
    selected_dir_ = root_path;
    root_expanded_ = true;
    create_mode_ = InlineCreateMode::None;
    edit_mode_ = InlineEditMode::None;
    ctx_open_ = false;
    root_node_ = FileNode{};
    refresh();
}

void Sidebar::refresh() {
    std::unordered_set<std::string> prev_expanded;
    collect_expanded(root_node_, prev_expanded);
    root_node_ = FileNode{};
    indexed_files_.clear();
    if (root_path_.empty()) return;
    std::error_code ec;
    if (!std::filesystem::exists(root_path_, ec)) return;
    if (selected_dir_.empty() || !std::filesystem::exists(selected_dir_, ec)) {
        selected_dir_ = root_path_;
    }
    root_node_.path = root_path_;
    root_node_.name = root_path_.filename().string();
    if (root_node_.name.empty()) root_node_.name = root_path_.string();
    root_node_.is_dir = true;
    root_node_.expanded = true;
    load_children(root_node_);
    restore_expanded(root_node_, prev_expanded, [this](FileNode& n) { load_children(n); });
    rebuild_index(root_path_, 0);
}

void Sidebar::collapse_recursive(FileNode& node) {
    for (auto& child : node.children) {
        if (child.is_dir) {
            child.expanded = false;
            collapse_recursive(child);
        }
    }
}

void Sidebar::collapse_all() {
    collapse_recursive(root_node_);
    selected_dir_ = root_path_;
}

FileNode* Sidebar::find_node_mut(FileNode& node, const std::filesystem::path& target) {
    if (node.path == target) return &node;
    for (auto& child : node.children) {
        if (child.is_dir) {
            if (FileNode* found = find_node_mut(child, target)) return found;
        }
    }
    return nullptr;
}

void Sidebar::begin_new_file(double time_sec) {
    if (root_path_.empty()) return;
    root_expanded_ = true;
    create_parent_ = selected_dir_.empty() ? root_path_ : selected_dir_;
    if (FileNode* parent = find_node_mut(root_node_, create_parent_)) {
        parent->expanded = true;
        if (!parent->loaded) load_children(*parent);
    }
    create_mode_ = InlineCreateMode::File;
    create_input_.clear(time_sec);
    edit_mode_ = InlineEditMode::None;
}

void Sidebar::begin_new_folder(double time_sec) {
    if (root_path_.empty()) return;
    root_expanded_ = true;
    create_parent_ = selected_dir_.empty() ? root_path_ : selected_dir_;
    if (FileNode* parent = find_node_mut(root_node_, create_parent_)) {
        parent->expanded = true;
        if (!parent->loaded) load_children(*parent);
    }
    create_mode_ = InlineCreateMode::Folder;
    create_input_.clear(time_sec);
    edit_mode_ = InlineEditMode::None;
}

bool Sidebar::begin_rename(const std::filesystem::path& target, double time_sec) {
    if (root_path_.empty() || target.empty()) return false;
    std::error_code ec;
    std::filesystem::path canon_root = std::filesystem::weakly_canonical(root_path_, ec);
    std::filesystem::path canon_target = std::filesystem::weakly_canonical(target, ec);
    if (canon_root.empty()) canon_root = root_path_;
    if (canon_target.empty()) canon_target = target;

    std::filesystem::path rel = canon_target.lexically_relative(canon_root);
    if (rel.empty() || rel.generic_string().rfind("..", 0) == 0 || rel == ".") {
        return false;
    }

    root_expanded_ = true;
    create_mode_ = InlineCreateMode::None;
    FileNode* cur = &root_node_;
    cur->expanded = true;
    if (!cur->loaded) load_children(*cur);

    std::filesystem::path matched_path = cur->path;
    auto it = rel.begin();
    for (; it != rel.end(); ++it) {
        std::filesystem::path part = *it;
        FileNode* next_node = nullptr;
        for (auto& ch : cur->children) {
            if (ch.path.filename() == part) {
                next_node = &ch;
                break;
            }
        }
        if (!next_node) return false;
        cur = next_node;
        matched_path = cur->path;
        auto next_it = it;
        ++next_it;
        if (next_it != rel.end() && cur->is_dir) {
            cur->expanded = true;
            if (!cur->loaded) load_children(*cur);
        }
    }

    edit_mode_ = InlineEditMode::Rename;
    edit_target_ = matched_path;
    scroll_to_edit_ = true;
    std::string fname = matched_path.filename().string();
    edit_input_.set(fname, time_sec);
    size_t dot = fname.rfind('.');
    if (dot != std::string::npos && dot > 0) {
        edit_input_.anchor = 0;
        edit_input_.cursor = dot;
    } else {
        edit_input_.select_all(time_sec);
    }
    return true;
}

void Sidebar::load_children(FileNode& node) {
    node.children.clear();
    node.loaded = true;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(node.path, ec)) {
        std::error_code tec;
        bool is_dir = entry.is_directory(tec);
        FileNode child;
        child.path = entry.path();
        child.name = entry.path().filename().string();
        child.is_dir = is_dir;
        node.children.push_back(std::move(child));
    }
    std::sort(node.children.begin(), node.children.end(), [](const FileNode& a, const FileNode& b) {
        if (a.is_dir != b.is_dir) return a.is_dir > b.is_dir;
        return a.name < b.name;
    });
}

void Sidebar::rebuild_index(const std::filesystem::path& dir, int depth) {
    if (depth > 8 || indexed_files_.size() >= 6000) return;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (indexed_files_.size() >= 6000) break;
        std::error_code tec;
        if (entry.is_directory(tec)) {
            if (!should_skip_dir(entry.path().filename().string())) {
                rebuild_index(entry.path(), depth + 1);
            }
        } else if (entry.is_regular_file(tec)) {
            indexed_files_.push_back(entry.path());
        }
    }
}

std::string Sidebar::workspace_name() const {
    if (root_path_.empty()) return {};
    std::string n = root_path_.filename().string();
    return n.empty() ? root_path_.string() : n;
}

float Sidebar::animated_width(const AppConfig& cfg, float scale, float dt, bool& out_animating) {
    float target = cfg.sidebar_visible ? cfg.sidebar_width * scale : 0.0f;
    if (!width_init_) {
        width_anim_.snap(target);
        width_init_ = true;
    } else {
        width_anim_.target = target;
    }
    if (!cfg.animations_enabled) {
        width_anim_.snap(target);
    } else {
        width_anim_.speed = 20.0f * cfg.animation_speed;
        out_animating |= width_anim_.step(dt);
    }
    return width_anim_.current;
}

SidebarAction Sidebar::render(ImDrawList* dl, ImFont* ui_font, ImFont* small_font, Rect bounds,
                              const AppConfig& cfg, float scale, float dt, double time_sec,
                              const std::filesystem::path& active_file,
                              float& in_out_width, bool blocked,
                              TooltipManager& tooltips, bool& out_animating) {
    SidebarAction action{};
    if (bounds.w < 4.0f) return action;

    const UiTheme& u = cfg.theme.ui;
    draw::fill_rect(dl, bounds, u.bg_sidebar);
    draw::line(dl, bounds.right() - 1.0f, bounds.y, bounds.right() - 1.0f, bounds.bottom(), u.border, 1.0f);

    dl->PushClipRect(ImVec2(bounds.x, bounds.y), ImVec2(bounds.right() - 1.0f, bounds.bottom()), true);

    float header_h = 30.0f * scale;
    float font_sz = ui_font->FontSize;
    float small_sz = small_font->FontSize;
    float pad_x = 12.0f * scale;

    Vec2 exp_sz = draw::measure_text(small_font, small_sz, "EXPLORER");
    draw::text(dl, small_font, small_sz, bounds.x + pad_x,
               bounds.y + (header_h - exp_sz.y) * 0.5f, u.text_muted, "EXPLORER");

    if (root_path_.empty()) {
        float btn_w = std::min(bounds.w - 28.0f * scale, 180.0f * scale);
        float btn_h = 30.0f * scale;
        Rect btn{bounds.x + (bounds.w - btn_w) * 0.5f, bounds.y + header_h + 24.0f * scale, btn_w, btn_h};
        auto hb = draw::hit_test(btn, blocked);
        if (hb.hovered) tooltips.register_hover(3001, btn, "Open a project folder in Explorer", "Ctrl+K");
        draw::fill_rounded_rect(dl, btn, hb.hovered ? u.bg_active : u.bg_panel, 5.0f * scale);
        draw::stroke_rounded_rect(dl, btn, u.border, 5.0f * scale, 1.0f);
        std::string_view lbl = "Open Folder";
        Vec2 lsz = draw::measure_text(ui_font, font_sz, lbl);
        draw::text(dl, ui_font, font_sz, btn.x + (btn.w - lsz.x) * 0.5f,
                   btn.y + (btn.h - lsz.y) * 0.5f, u.text_primary, lbl);
        if (hb.clicked) action.open_folder_requested = true;
        dl->PopClipRect();
        return action;
    }

    float ws_row_h = 26.0f * scale;
    Rect ws_row{bounds.x, bounds.y + header_h, bounds.w - 1.0f, ws_row_h};
    draw::fill_rect(dl, ws_row, u.bg_titlebar.with_alpha(120));
    draw::line(dl, ws_row.x, ws_row.bottom() - 1.0f, ws_row.right(), ws_row.bottom() - 1.0f, u.border.with_alpha(90), 1.0f);

    float icon_sz = 22.0f * scale;
    float icon_y = ws_row.y + (ws_row.h - icon_sz) * 0.5f;
    float right_edge_ws = ws_row.right() - 6.0f * scale;

    Rect btn_collapse  {right_edge_ws - icon_sz, icon_y, icon_sz, icon_sz};
    Rect btn_refresh   {btn_collapse.x - icon_sz - 2.0f * scale, icon_y, icon_sz, icon_sz};
    Rect btn_new_folder{btn_refresh.x - icon_sz - 2.0f * scale, icon_y, icon_sz, icon_sz};
    Rect btn_new_file  {btn_new_folder.x - icon_sz - 2.0f * scale, icon_y, icon_sz, icon_sz};

    float ws_cy = ws_row.y + ws_row.h * 0.5f;
    Rect ws_toggle_rect{ws_row.x, ws_row.y, std::max(20.0f, btn_new_file.x - ws_row.x - 2.0f * scale), ws_row.h};
    auto hws = draw::hit_test(ws_toggle_rect, blocked);
    if (hws.hovered) {
        draw::fill_rect(dl, ws_toggle_rect, u.bg_hover.with_alpha(120));
        tooltips.register_hover(3009, ws_toggle_rect, root_expanded_ ? "Collapse Project" : "Expand Project");
    }
    if (hws.clicked) {
        root_expanded_ = !root_expanded_;
    }

    draw::icon_chevron(dl, ws_row.x + 12.0f * scale, ws_cy, 8.0f * scale, root_expanded_, u.text_secondary);
    std::string ws_name = workspace_name();
    Vec2 wsz = draw::measure_text(ui_font, font_sz, ws_name);
    float ws_clip_w = std::max(20.0f, btn_new_file.x - (ws_row.x + 24.0f * scale) - 4.0f * scale);
    draw::text_clipped(dl, ui_font, font_sz, Rect{ws_row.x + 24.0f * scale, ws_row.y, ws_clip_w, ws_row.h},
                       ws_row.x + 24.0f * scale, ws_cy - wsz.y * 0.5f, u.text_primary, ws_name);

    auto draw_ws_btn = [&](uint64_t tid, Rect r, const char* tip, auto glyph) {
        auto h = draw::hit_test(r, blocked);
        if (h.hovered) {
            draw::fill_rounded_rect(dl, r, u.bg_hover, 4.0f * scale);
            tooltips.register_hover(tid, r, tip);
        }
        glyph(r.x + r.w * 0.5f, r.y + r.h * 0.5f, h.hovered ? u.text_primary : u.text_secondary);
        return h.clicked;
    };

    if (draw_ws_btn(3010, btn_new_file, "New File", [&](float x, float y, Color c) {
            draw::icon_file_plus(dl, x, y, 13.0f * scale, c);
        })) {
        begin_new_file(time_sec);
    }
    if (draw_ws_btn(3011, btn_new_folder, "New Folder", [&](float x, float y, Color c) {
            draw::icon_folder_plus(dl, x, y, 13.0f * scale, c);
        })) {
        begin_new_folder(time_sec);
    }
    if (draw_ws_btn(3012, btn_refresh, "Refresh", [&](float x, float y, Color c) {
            draw::icon_refresh(dl, x, y, 12.0f * scale, c);
        })) {
        refresh();
    }
    if (draw_ws_btn(3013, btn_collapse, "Collapse All", [&](float x, float y, Color c) {
            draw::icon_collapse_all(dl, x, y, 12.0f * scale, c);
        })) {
        collapse_all();
    }

    Rect list_rect{bounds.x, ws_row.bottom(), bounds.w - 1.0f, std::max(20.0f, bounds.bottom() - ws_row.bottom())};
    std::vector<FlatEntry> entries;
    if (root_expanded_) {
        flatten_tree(root_node_, 0, entries);
    }

    int inline_insert_pos = -1;
    int inline_depth = 0;
    if (create_mode_ != InlineCreateMode::None) {
        if (create_parent_ == root_path_) {
            inline_insert_pos = 0;
            inline_depth = 0;
        } else {
            for (size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].node->path == create_parent_) {
                    inline_insert_pos = static_cast<int>(i) + 1;
                    inline_depth = entries[i].depth + 1;
                    break;
                }
            }
            if (inline_insert_pos < 0) {
                inline_insert_pos = 0;
                inline_depth = 0;
            }
        }
    }

    float row_h = 24.0f * scale;
    size_t total_visual_rows = entries.size() + (inline_insert_pos >= 0 ? 1 : 0);
    float content_h = static_cast<float>(total_visual_rows) * row_h + 8.0f * scale;
    float max_scroll = std::max(0.0f, content_h - list_rect.h);

    if (scroll_to_edit_ && edit_mode_ == InlineEditMode::Rename) {
        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].node->path == edit_target_) {
                float item_y = static_cast<float>(i) * row_h;
                if (item_y < scroll_y_.target) {
                    scroll_y_.target = item_y;
                } else if (item_y + row_h > scroll_y_.target + list_rect.h) {
                    scroll_y_.target = std::clamp(item_y + row_h - list_rect.h, 0.0f, max_scroll);
                }
                break;
            }
        }
        scroll_to_edit_ = false;
    }

    ImGuiIO& io = ImGui::GetIO();
    if (!blocked && list_rect.contains(io.MousePos.x, io.MousePos.y) && io.MouseWheel != 0.0f) {
        scroll_y_.target = std::clamp(scroll_y_.target - io.MouseWheel * 44.0f * scale, 0.0f, max_scroll);
    }
    scroll_y_.target = std::clamp(scroll_y_.target, 0.0f, max_scroll);
    if (!cfg.animations_enabled || !cfg.smooth_scroll) {
        scroll_y_.snap(scroll_y_.target);
    } else {
        scroll_y_.speed = 20.0f * cfg.animation_speed;
        out_animating |= scroll_y_.step(dt);
    }

    dl->PushClipRect(ImVec2(list_rect.x, list_rect.y), ImVec2(list_rect.right(), list_rect.bottom()), true);

    auto render_inline_row = [&](float ry, int depth) {
        Rect row{list_rect.x, ry, list_rect.w, row_h};
        float indent = 10.0f * scale + static_cast<float>(depth) * 14.0f * scale;
        float row_cy = row.y + row.h * 0.5f;

        if (create_mode_ == InlineCreateMode::Folder) {
            draw::icon_folder(dl, row.x + indent + 19.0f * scale, row_cy, 12.0f * scale, false, u.text_secondary);
        } else {
            draw::icon_file(dl, row.x + indent + 19.0f * scale, row_cy, 11.5f * scale, u.text_secondary);
        }

        float box_x = row.x + indent + 29.0f * scale;
        Rect box{box_x, row.y + 2.0f * scale, std::max(40.0f, row.right() - box_x - 8.0f * scale), row.h - 4.0f * scale};
        draw::fill_rounded_rect(dl, box, u.bg_panel, 3.0f * scale);
        draw::stroke_rounded_rect(dl, box, u.accent.with_alpha(170), 3.0f * scale, 1.0f);

        float tx = box.x + 6.0f * scale;
        if (create_input_.text.empty()) {
            const char* hint = (create_mode_ == InlineCreateMode::Folder) ? "folder name" : "file name";
            Vec2 hsz = draw::measure_text(ui_font, font_sz, hint);
            draw::text_clipped(dl, ui_font, font_sz, box, tx, row_cy - hsz.y * 0.5f, u.text_muted, hint);
        } else {
            Vec2 tsz = draw::measure_text(ui_font, font_sz, create_input_.text);
            create_input_.draw_selection(dl, ui_font, font_sz, tx, row_cy - tsz.y * 0.5f, tsz.y, u.selection);
            draw::text_clipped(dl, ui_font, font_sz, box, tx, row_cy - tsz.y * 0.5f, u.text_primary, create_input_.text);
        }

        std::string_view prefix(create_input_.text.data(), std::min(create_input_.cursor, create_input_.text.size()));
        float cx = tx + draw::measure_text(ui_font, font_sz, prefix).x;
        float ch = font_sz + 1.0f * scale;
        draw::caret(dl, cx, row_cy - ch * 0.5f, ch, u.cursor, time_sec, create_input_.last_edit_time, cfg.caret_blink);
        if (cfg.caret_blink) out_animating = true;

        if (!blocked) {
            bool submitted = false;
            bool cancelled = false;
            create_input_.handle_input(time_sec, submitted, cancelled);
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !box.contains(io.MousePos.x, io.MousePos.y) &&
                !btn_new_file.contains(io.MousePos.x, io.MousePos.y) &&
                !btn_new_folder.contains(io.MousePos.x, io.MousePos.y)) {
                cancelled = true;
            }
            if (cancelled) {
                create_mode_ = InlineCreateMode::None;
            } else if (submitted) {
                std::string name = create_input_.text;
                while (!name.empty() && name.front() == ' ') name.erase(name.begin());
                while (!name.empty() && name.back() == ' ') name.pop_back();
                if (!name.empty()) {
                    std::filesystem::path target = create_parent_ / name;
                    std::error_code ec;
                    if (create_mode_ == InlineCreateMode::Folder) {
                        if (std::filesystem::create_directories(target, ec)) {
                            selected_dir_ = target;
                            refresh();
                            action.status_message = "Created folder " + name;
                        } else {
                            action.status_message = "Could not create folder";
                        }
                    } else {
                        if (target.has_parent_path()) std::filesystem::create_directories(target.parent_path(), ec);
                        if (!std::filesystem::exists(target, ec)) {
                            std::ofstream f(target, std::ios::binary);
                        }
                        refresh();
                        action.open_file = target;
                        action.status_message = "Created " + name;
                    }
                }
                create_mode_ = InlineCreateMode::None;
            }
        }
    };

    float start_y = list_rect.y - scroll_y_.current;
    size_t visual_idx = 0;

    auto draw_inline_if_match = [&](int pos) {
        if (inline_insert_pos == pos) {
            float ry = start_y + static_cast<float>(visual_idx) * row_h;
            if (ry + row_h >= list_rect.y && ry <= list_rect.bottom()) {
                render_inline_row(ry, inline_depth);
            }
            ++visual_idx;
        }
    };

    draw_inline_if_match(0);

    for (size_t i = 0; i < entries.size(); ++i) {
        float ry = start_y + static_cast<float>(visual_idx) * row_h;
        ++visual_idx;

        if (ry + row_h >= list_rect.y && ry <= list_rect.bottom()) {
            FileNode* node = entries[i].node;
            int depth = entries[i].depth;
            Rect row{list_rect.x, ry, list_rect.w, row_h};
            bool is_active = !active_file.empty() && node->path == active_file;
            bool is_sel_dir = node->is_dir && node->path == selected_dir_;
            bool is_editing = edit_mode_ == InlineEditMode::Rename && edit_target_ == node->path;
            auto hr = draw::hit_test(row, blocked || !list_rect.contains(io.MousePos.x, io.MousePos.y) ||
                                          create_mode_ != InlineCreateMode::None);

            if (is_active) {
                draw::fill_rect(dl, row, u.bg_active);
                draw::fill_rect(dl, Rect{row.x, row.y + 3.0f * scale, 2.0f, row.h - 6.0f * scale}, u.accent);
            } else if (is_sel_dir) {
                draw::fill_rect(dl, row, u.bg_hover.with_alpha(150));
            } else if (hr.hovered) {
                draw::fill_rect(dl, row, u.bg_hover);
            }

            float indent = 10.0f * scale + static_cast<float>(depth) * 14.0f * scale;
            float row_cy = row.y + row.h * 0.5f;

            if (node->is_dir) {
                draw::icon_chevron(dl, row.x + indent + 5.0f * scale, row_cy, 8.0f * scale, node->expanded, u.text_muted);
                draw::icon_folder(dl, row.x + indent + 19.0f * scale, row_cy, 12.0f * scale, node->expanded, u.text_secondary);
            } else {
                draw::icon_file(dl, row.x + indent + 19.0f * scale, row_cy, 11.5f * scale,
                                is_active ? u.text_primary : u.text_muted);
            }

            float tx = row.x + indent + 31.0f * scale;

            if (is_editing) {
                Rect box{tx, row.y + 2.0f * scale, std::max(40.0f, row.right() - tx - 8.0f * scale), row.h - 4.0f * scale};
                draw::fill_rounded_rect(dl, box, u.bg_panel, 3.0f * scale);
                draw::stroke_rounded_rect(dl, box, u.accent.with_alpha(170), 3.0f * scale, 1.0f);

                float etx = box.x + 4.0f * scale;
                Vec2 tsz = draw::measure_text(ui_font, font_sz, edit_input_.text);
                edit_input_.draw_selection(dl, ui_font, font_sz, etx, row_cy - tsz.y * 0.5f, tsz.y, u.selection);
                draw::text_clipped(dl, ui_font, font_sz, box, etx, row_cy - tsz.y * 0.5f, u.text_primary, edit_input_.text);

                std::string_view prefix(edit_input_.text.data(), std::min(edit_input_.cursor, edit_input_.text.size()));
                float cx = etx + draw::measure_text(ui_font, font_sz, prefix).x;
                float ch = font_sz + 1.0f * scale;
                draw::caret(dl, cx, row_cy - ch * 0.5f, ch, u.cursor, time_sec, edit_input_.last_edit_time, cfg.caret_blink);
                if (cfg.caret_blink) out_animating = true;

                if (!blocked) {
                    bool submitted = false;
                    bool cancelled = false;
                    edit_input_.handle_input(time_sec, submitted, cancelled);
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !box.contains(io.MousePos.x, io.MousePos.y)) {
                        cancelled = true;
                    }
                    if (cancelled) {
                        edit_mode_ = InlineEditMode::None;
                    } else if (submitted) {
                        std::string new_name = edit_input_.text;
                        while (!new_name.empty() && new_name.front() == ' ') new_name.erase(new_name.begin());
                        while (!new_name.empty() && new_name.back() == ' ') new_name.pop_back();
                        if (!new_name.empty() && new_name != node->name) {
                            std::filesystem::path old_path = node->path;
                            std::filesystem::path new_path = old_path.parent_path() / new_name;
                            std::error_code ec;
                            std::filesystem::rename(old_path, new_path, ec);
                            if (!ec) {
                                action.renamed_from = old_path;
                                action.renamed_to = new_path;
                                refresh();
                                action.status_message = "Renamed to " + new_name;
                            } else {
                                action.status_message = "Rename failed";
                            }
                        }
                        edit_mode_ = InlineEditMode::None;
                    }
                }
            } else {
                Vec2 nsz = draw::measure_text(ui_font, font_sz, node->name);
                Color tc = is_active ? u.text_primary : (hr.hovered ? u.text_primary : u.text_secondary);
                draw::text_clipped(dl, ui_font, font_sz,
                                   Rect{tx, row.y, std::max(10.0f, row.right() - tx - 6.0f * scale), row.h},
                                   tx, row_cy - nsz.y * 0.5f, tc, node->name);
            }

            if (!is_editing && hr.hovered && !blocked && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                ctx_open_ = true;
                ctx_target_ = node->path;
                ctx_target_is_dir_ = node->is_dir;
                ctx_pos_ = io.MousePos;
                if (node->is_dir) selected_dir_ = node->path;
            }

            if (hr.clicked && !is_editing) {
                if (node->is_dir) {
                    node->expanded = !node->expanded;
                    if (node->expanded && !node->loaded) load_children(*node);
                    selected_dir_ = node->path;
                } else {
                    selected_dir_ = node->path.has_parent_path() ? node->path.parent_path() : root_path_;
                    action.open_file = node->path;
                }
            }
        }

        draw_inline_if_match(static_cast<int>(i) + 1);
    }

    dl->PopClipRect();

    if (ctx_open_) {
        float menu_w = 170.0f * scale;
        float item_h = 28.0f * scale;

        struct MenuItem {
            const char* label;
            CtxMenuItem id;
        };
        MenuItem items[] = {
            {"New File",   CtxMenuItem::NewFile},
            {"New Folder", CtxMenuItem::NewFolder},
            {"Rename",     CtxMenuItem::Rename},
            {"Duplicate",  CtxMenuItem::Duplicate},
            {"Copy Path",  CtxMenuItem::CopyPath},
            {"Delete",     CtxMenuItem::Delete},
        };
        int item_count = 6;

        float menu_h = static_cast<float>(item_count) * item_h + 8.0f * scale;
        float mx = ctx_pos_.x;
        float my = ctx_pos_.y;
        if (mx + menu_w > bounds.right()) mx = bounds.right() - menu_w;
        if (my + menu_h > bounds.bottom()) my = bounds.bottom() - menu_h;
        Rect menu_rect{mx, my, menu_w, menu_h};

        draw::fill_rounded_rect(dl, Rect{menu_rect.x + 2.0f, menu_rect.y + 2.0f, menu_rect.w, menu_rect.h},
                                Color::rgb(0, 0, 0, 80), 6.0f * scale);
        draw::fill_rounded_rect(dl, menu_rect, u.bg_panel, 6.0f * scale);
        draw::stroke_rounded_rect(dl, menu_rect, u.border, 6.0f * scale, 1.0f);

        CtxMenuItem picked = CtxMenuItem::None;
        float iy = menu_rect.y + 4.0f * scale;
        for (int j = 0; j < item_count; ++j) {
            Rect irow{menu_rect.x + 4.0f * scale, iy, menu_w - 8.0f * scale, item_h};
            auto ihm = draw::hit_test(irow, false);
            if (ihm.hovered) draw::fill_rounded_rect(dl, irow, u.bg_hover, 4.0f * scale);
            Color tc = (items[j].id == CtxMenuItem::Delete)
                       ? Color::rgb(220, 80, 80)
                       : (ihm.hovered ? u.text_primary : u.text_secondary);
            Vec2 itsz = draw::measure_text(ui_font, font_sz, items[j].label);
            draw::text(dl, ui_font, font_sz, irow.x + 10.0f * scale,
                       irow.y + (irow.h - itsz.y) * 0.5f, tc, items[j].label);
            if (ihm.clicked) picked = items[j].id;
            iy += item_h;
        }

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !menu_rect.contains(io.MousePos.x, io.MousePos.y)) {
            ctx_open_ = false;
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !menu_rect.contains(io.MousePos.x, io.MousePos.y)) {
            ctx_open_ = false;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            ctx_open_ = false;
        }

        if (picked != CtxMenuItem::None) {
            ctx_open_ = false;
            std::error_code ec;
            switch (picked) {
                case CtxMenuItem::NewFile: {
                    std::filesystem::path parent = ctx_target_is_dir_ ? ctx_target_ : ctx_target_.parent_path();
                    selected_dir_ = parent;
                    begin_new_file(time_sec);
                    break;
                }
                case CtxMenuItem::NewFolder: {
                    std::filesystem::path parent = ctx_target_is_dir_ ? ctx_target_ : ctx_target_.parent_path();
                    selected_dir_ = parent;
                    begin_new_folder(time_sec);
                    break;
                }
                case CtxMenuItem::Rename:
                    edit_mode_ = InlineEditMode::Rename;
                    edit_target_ = ctx_target_;
                    edit_input_.set(ctx_target_.filename().string(), time_sec);
                    {
                        std::string fn = ctx_target_.filename().string();
                        size_t dot = fn.rfind('.');
                        if (dot != std::string::npos && dot > 0) {
                            edit_input_.anchor = 0;
                            edit_input_.cursor = dot;
                        } else {
                            edit_input_.select_all(time_sec);
                        }
                    }
                    break;
                case CtxMenuItem::Duplicate: {
                    std::filesystem::path src = ctx_target_;
                    std::string stem = src.stem().string();
                    std::string ext  = src.extension().string();
                    std::filesystem::path parent = src.parent_path();
                    std::filesystem::path dst = parent / (stem + "_copy" + ext);
                    int n = 1;
                    while (std::filesystem::exists(dst, ec)) {
                        dst = parent / (stem + "_copy" + std::to_string(++n) + ext);
                    }
                    if (ctx_target_is_dir_) {
                        std::filesystem::copy(src, dst, std::filesystem::copy_options::recursive, ec);
                    } else {
                        std::filesystem::copy_file(src, dst, ec);
                    }
                    if (!ec) {
                        refresh();
                        action.status_message = "Duplicated " + src.filename().string();
                    } else {
                        action.status_message = "Duplicate failed";
                    }
                    break;
                }
                case CtxMenuItem::CopyPath:
                    platform::set_clipboard(ctx_target_.string());
                    action.status_message = "Copied path";
                    break;
                case CtxMenuItem::Delete:
                    if (std::filesystem::remove_all(ctx_target_, ec) > 0) {
                        refresh();
                        action.status_message = "Deleted " + ctx_target_.filename().string();
                    } else {
                        action.status_message = "Delete failed";
                    }
                    break;
                default: break;
            }
        }
    }

    dl->PopClipRect();

    Rect splitter{bounds.right() - 4.0f * scale, bounds.y, 8.0f * scale, bounds.h};
    auto hs = draw::hit_test(splitter, blocked);
    if (hs.hovered || resizing_) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        draw::line(dl, bounds.right() - 1.0f, bounds.y, bounds.right() - 1.0f, bounds.bottom(), u.accent.with_alpha(140), 2.0f);
    }
    if (hs.clicked) resizing_ = true;
    if (resizing_) {
        if (io.MouseDown[0]) {
            in_out_width = std::clamp((io.MousePos.x - bounds.x) / scale, 160.0f, 500.0f);
            width_anim_.snap(in_out_width * scale);
        } else {
            resizing_ = false;
        }
    }

    return action;
}

}
