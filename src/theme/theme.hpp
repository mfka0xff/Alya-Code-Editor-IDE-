#pragma once

#include "core/types.hpp"

#include <array>
#include <cstddef>
#include <string_view>

namespace alya {

enum class LanguageId : uint8_t {
    Plain = 0,
    Cpp,
    C,
    Asm,
    Rust,
    Zig,
    Go,
    Java,
    CSharp,
    Swift,
    Kotlin,
    ObjC,
    Python,
    JavaScript,
    TypeScript,
    Php,
    Ruby,
    Lua,
    Perl,
    Html,
    Css,
    Sql,
    Shell,
    PowerShell,
    Batch,
    AppleScript,
    CMake,
    Makefile,
    Dockerfile,
    Json,
    Yaml,
    Toml,
    Xml,
    Ini,
    Glsl,
    Hlsl,
    Markdown,
    Count
};

struct SyntaxColors {
    Color plain;
    Color keyword;
    Color control;
    Color type;
    Color function;
    Color string;
    Color number;
    Color comment;
    Color preproc;
    Color op;
};

struct UiTheme {
    Color bg_editor;
    Color bg_sidebar;
    Color bg_titlebar;
    Color bg_statusbar;
    Color bg_panel;
    Color bg_hover;
    Color bg_active;
    Color border;
    Color text_primary;
    Color text_secondary;
    Color text_muted;
    Color accent;
    Color cursor;
    Color selection;
    Color line_highlight;
    Color gutter_text;
    Color gutter_active;
    Color scrollbar;
    Color dirty_dot;
};

struct Theme {
    UiTheme ui{};
    std::array<SyntaxColors, static_cast<size_t>(LanguageId::Count)> languages{};

    static Theme obsidian_default();
    static Theme slate_gray();
    static Theme monochrome();

    const SyntaxColors& syntax_for(LanguageId lang) const {
        return languages[static_cast<size_t>(lang)];
    }

    SyntaxColors& syntax_for(LanguageId lang) {
        return languages[static_cast<size_t>(lang)];
    }
};

std::string_view language_name(LanguageId lang);

struct UiColorField {
    const char* key;
    const char* label;
    Color UiTheme::* member;
};

const std::array<UiColorField, 19>& ui_color_fields();

}
