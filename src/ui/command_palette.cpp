#include "ui/command_palette.hpp"

#include "ui/draw.hpp"

#include <algorithm>
#include <cctype>

namespace alya {

namespace {

struct CommandDef {
    PaletteCommandId id;
    const char* label;
    const char* shortcut;
};

constexpr CommandDef kCommands[] = {
    {PaletteCommandId::NewFile, "File: New Untitled File", "Ctrl+N"},
    {PaletteCommandId::OpenFile, "File: Open File...", "Ctrl+O"},
    {PaletteCommandId::OpenFolder, "File: Open Folder...", "Ctrl+K"},
    {PaletteCommandId::SaveFile, "File: Save", "Ctrl+S"},
    {PaletteCommandId::SaveFileAs, "File: Save As...", "Ctrl+Shift+S"},
    {PaletteCommandId::ToggleSidebar, "View: Toggle Sidebar", "Ctrl+B"},
    {PaletteCommandId::ToggleSettings, "Alya: Open Settings", "Ctrl+,"},
    {PaletteCommandId::ToggleThemePanel, "Theme: Customize Colors", "Ctrl+T"},
    {PaletteCommandId::ToggleHelp, "Help: Guide & Shortcuts", "F1"},
    {PaletteCommandId::PresetObsidian, "Theme: Preset - Alya Obsidian", ""},
    {PaletteCommandId::PresetSlate, "Theme: Preset - Alya Slate Gray", ""},
    {PaletteCommandId::PresetMonochrome, "Theme: Preset - Alya Monochrome", ""},
    {PaletteCommandId::FontIncrease, "Editor: Increase Font Size", "Ctrl+="},
    {PaletteCommandId::FontDecrease, "Editor: Decrease Font Size", "Ctrl+-"}
};

bool fuzzy_match(std::string_view pattern, std::string_view text, int& out_score) {
    if (pattern.empty()) {
        out_score = 0;
        return true;
    }
    size_t pi = 0;
    int score = 0;
    int streak = 0;
    for (size_t ti = 0; ti < text.size() && pi < pattern.size(); ++ti) {
        char pc = static_cast<char>(std::tolower(static_cast<unsigned char>(pattern[pi])));
        char tc = static_cast<char>(std::tolower(static_cast<unsigned char>(text[ti])));
        if (pc == tc) {
            ++pi;
            ++streak;
            score += 10 + streak * 4;
            if (ti == 0 || text[ti - 1] == '/' || text[ti - 1] == '\\' || text[ti - 1] == '_' || text[ti - 1] == ' ') {
                score += 12;
            }
        } else {
            streak = 0;
        }
    }
    out_score = score;
    return pi == pattern.size();
}

}

void CommandPalette::open(PaletteMode mode, double time_sec) {
    open_ = true;
    just_opened_ = true;
    mode_ = mode;
    input_.clear(time_sec);
    selected_ = 0;
}

void CommandPalette::close() {
    open_ = false;
}

PaletteAction CommandPalette::render(ImDrawList* dl, ImFont* ui_font, ImFont* small_font, Rect viewport,
                                     const AppConfig& cfg, float scale, float dt, double time_sec,
                                     const std::filesystem::path& workspace_root,
                                     const std::vector<std::filesystem::path>& files,
                                     bool& out_animating) {
    PaletteAction action{};
    open_anim_.target = open_ ? 1.0f : 0.0f;
    if (!cfg.animations_enabled) {
        open_anim_.snap(open_anim_.target);
    } else {
        open_anim_.speed = 24.0f * cfg.animation_speed;
        out_animating |= open_anim_.step(dt);
    }

    if (!open_ && open_anim_.current < 0.02f) {
        return action;
    }

    const UiTheme& u = cfg.theme.ui;
    float a = open_anim_.current;

    draw::fill_rect(dl, viewport, Color::rgb(0, 0, 0, static_cast<uint8_t>(110.0f * a)));

    struct RowItem {
        std::string label;
        std::string detail;
        int score = 0;
        size_t index = 0;
    };

    std::vector<RowItem> rows;
    if (mode_ == PaletteMode::Files) {
        rows.reserve(std::min<size_t>(files.size(), 64));
        for (size_t i = 0; i < files.size(); ++i) {
            std::error_code ec;
            std::string rel = workspace_root.empty()
                ? files[i].filename().string()
                : std::filesystem::relative(files[i], workspace_root, ec).string();
            if (rel.empty()) {
                rel = files[i].filename().string();
            }
            int score = 0;
            if (fuzzy_match(input_.text, rel, score)) {
                rows.push_back(RowItem{files[i].filename().string(), std::move(rel), score, i});
            }
        }
        std::sort(rows.begin(), rows.end(), [](const RowItem& x, const RowItem& y) {
            return x.score > y.score;
        });
        if (rows.size() > 14) {
            rows.resize(14);
        }
    } else {
        for (size_t i = 0; i < sizeof(kCommands) / sizeof(kCommands[0]); ++i) {
            int score = 0;
            if (fuzzy_match(input_.text, kCommands[i].label, score)) {
                rows.push_back(RowItem{kCommands[i].label, kCommands[i].shortcut, score, i});
            }
        }
        std::sort(rows.begin(), rows.end(), [](const RowItem& x, const RowItem& y) {
            return x.score > y.score;
        });
    }

    if (rows.empty()) {
        selected_ = 0;
    } else {
        selected_ = std::clamp(selected_, 0, static_cast<int>(rows.size()) - 1);
    }

    float modal_w = std::min(560.0f * scale, viewport.w - 40.0f * scale);
    float row_h = 30.0f * scale;
    float input_h = 42.0f * scale;
    float list_h = static_cast<float>(std::max<size_t>(1, std::min<size_t>(rows.size(), 10))) * row_h + 8.0f * scale;
    float modal_h = input_h + list_h;
    float y_offset = (1.0f - a) * -14.0f * scale;
    Rect modal{
        viewport.x + (viewport.w - modal_w) * 0.5f,
        viewport.y + 58.0f * scale + y_offset,
        modal_w,
        modal_h
    };

    draw::fill_rounded_rect(dl, modal, u.bg_panel.with_alpha_f(a), 8.0f * scale);
    draw::stroke_rounded_rect(dl, modal, u.border.with_alpha_f(a), 8.0f * scale, 1.0f);

    float font_sz = ui_font->FontSize;
    float small_sz = small_font->FontSize;
    float input_x = modal.x + 36.0f * scale;
    draw::icon_search(dl, modal.x + 18.0f * scale, modal.y + input_h * 0.5f, 12.0f * scale,
                      u.text_secondary.with_alpha_f(a));

    if (input_.text.empty()) {
        std::string_view placeholder = (mode_ == PaletteMode::Files)
            ? "Search workspace files..."
            : "Type a command...";
        Vec2 psz = draw::measure_text(ui_font, font_sz, placeholder);
        draw::text_clipped(dl, ui_font, font_sz,
                           Rect{input_x, modal.y, modal.w - 50.0f * scale, input_h},
                           input_x, modal.y + (input_h - psz.y) * 0.5f,
                           u.text_muted.with_alpha_f(a), placeholder);
    } else {
        Vec2 qsz = draw::measure_text(ui_font, font_sz, input_.text);
        input_.draw_selection(dl, ui_font, font_sz, input_x, modal.y + (input_h - qsz.y) * 0.5f, qsz.y,
                              u.selection.with_alpha_f(a));
        draw::text_clipped(dl, ui_font, font_sz,
                           Rect{input_x, modal.y, modal.w - 50.0f * scale, input_h},
                           input_x, modal.y + (input_h - qsz.y) * 0.5f,
                           u.text_primary.with_alpha_f(a), input_.text);
    }

    if (open_) {
        std::string_view prefix(input_.text.data(), std::min(input_.cursor, input_.text.size()));
        float caret_x = input_x + draw::measure_text(ui_font, font_sz, prefix).x;
        float caret_h = font_sz + 2.0f * scale;
        float caret_y = modal.y + (input_h - caret_h) * 0.5f;
        draw::caret(dl, caret_x, caret_y, caret_h, u.cursor.with_alpha_f(a),
                    time_sec, input_.last_edit_time, cfg.caret_blink);
        if (cfg.caret_blink) {
            out_animating = true;
        }
    }

    draw::line(dl, modal.x, modal.y + input_h, modal.right(), modal.y + input_h, u.border.with_alpha_f(a), 1.0f);

    if (open_) {
        ImGuiIO& io = ImGui::GetIO();
        if (!just_opened_ && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !modal.contains(io.MousePos.x, io.MousePos.y)) {
            close();
        }
        just_opened_ = false;
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, true) && !rows.empty()) {
            selected_ = (selected_ + 1) % static_cast<int>(rows.size());
        } else if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, true) && !rows.empty()) {
            selected_ = (selected_ - 1 + static_cast<int>(rows.size())) % static_cast<int>(rows.size());
        } else {
            bool submitted = false;
            bool cancelled = false;
            if (input_.handle_input(time_sec, submitted, cancelled)) {
                selected_ = 0;
            }
            if (cancelled) {
                close();
            } else if (submitted && !rows.empty()) {
                size_t idx = rows[static_cast<size_t>(selected_)].index;
                if (mode_ == PaletteMode::Files) {
                    action.open_file = files[idx];
                } else {
                    action.command = kCommands[idx].id;
                }
                close();
            }
        }
    }

    float ry = modal.y + input_h + 4.0f * scale;
    size_t visible_rows = std::min<size_t>(rows.size(), 10);
    if (rows.empty()) {
        Vec2 nsz = draw::measure_text(ui_font, font_sz, "No matching results");
        draw::text(dl, ui_font, font_sz, modal.x + 16.0f * scale, ry + (row_h - nsz.y) * 0.5f,
                   u.text_muted.with_alpha_f(a), "No matching results");
    }

    for (size_t i = 0; i < visible_rows; ++i) {
        Rect r{modal.x + 6.0f * scale, ry, modal.w - 12.0f * scale, row_h};
        auto hr = draw::hit_test(r, !open_);
        if (hr.hovered) {
            selected_ = static_cast<int>(i);
        }
        bool is_sel = static_cast<int>(i) == selected_;
        if (is_sel) {
            draw::fill_rounded_rect(dl, r, u.bg_active.with_alpha_f(a), 5.0f * scale);
        }

        Vec2 lsz = draw::measure_text(ui_font, font_sz, rows[i].label);
        draw::text_clipped(dl, ui_font, font_sz,
                           Rect{r.x + 10.0f * scale, r.y, r.w * 0.52f, r.h},
                           r.x + 10.0f * scale, r.y + (r.h - lsz.y) * 0.5f,
                           u.text_primary.with_alpha_f(a), rows[i].label);

        if (!rows[i].detail.empty()) {
            Vec2 dsz = draw::measure_text(small_font, small_sz, rows[i].detail);
            float dx = std::max(r.x + r.w * 0.54f, r.right() - dsz.x - 10.0f * scale);
            draw::text_clipped(dl, small_font, small_sz,
                               Rect{r.x + r.w * 0.54f, r.y, r.w * 0.44f, r.h},
                               dx, r.y + (r.h - dsz.y) * 0.5f,
                               u.text_muted.with_alpha_f(a), rows[i].detail);
        }

        if (hr.clicked) {
            size_t idx = rows[i].index;
            if (mode_ == PaletteMode::Files) {
                action.open_file = files[idx];
            } else {
                action.command = kCommands[idx].id;
            }
            close();
        }
        ry += row_h;
    }

    return action;
}

}
