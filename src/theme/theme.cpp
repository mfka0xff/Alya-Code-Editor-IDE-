#include "theme/theme.hpp"

#include <cstdio>

namespace alya {

std::string Color::to_hex() const {
    char buf[10]{};
    if (a == 255) {
        std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", r, g, b);
    } else {
        std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", r, g, b, a);
    }
    return std::string(buf);
}

bool Color::from_hex(std::string_view hex, Color& out) {
    if (!hex.empty() && hex.front() == '#') {
        hex.remove_prefix(1);
    }
    if (hex.size() != 6 && hex.size() != 8) {
        return false;
    }
    auto parse_byte = [](std::string_view s, uint8_t& val) -> bool {
        auto nibble = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
            if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
            return -1;
        };
        int hi = nibble(s[0]);
        int lo = nibble(s[1]);
        if (hi < 0 || lo < 0) return false;
        val = static_cast<uint8_t>((hi << 4) | lo);
        return true;
    };
    Color c{};
    if (!parse_byte(hex.substr(0, 2), c.r) ||
        !parse_byte(hex.substr(2, 2), c.g) ||
        !parse_byte(hex.substr(4, 2), c.b)) {
        return false;
    }
    c.a = 255;
    if (hex.size() == 8 && !parse_byte(hex.substr(6, 2), c.a)) {
        return false;
    }
    out = c;
    return true;
}

namespace {

UiTheme base_obsidian_ui() {
    UiTheme u{};
    u.bg_editor      = Color::rgb(14, 15, 18);
    u.bg_sidebar     = Color::rgb(19, 21, 26);
    u.bg_titlebar    = Color::rgb(22, 24, 30);
    u.bg_statusbar   = Color::rgb(22, 24, 30);
    u.bg_panel       = Color::rgb(26, 29, 36);
    u.bg_hover       = Color::rgb(35, 39, 49);
    u.bg_active      = Color::rgb(44, 49, 62);
    u.border         = Color::rgb(40, 44, 54);
    u.text_primary   = Color::rgb(255, 255, 255);
    u.text_secondary = Color::rgb(184, 190, 202);
    u.text_muted     = Color::rgb(112, 118, 134);
    u.accent         = Color::rgb(232, 234, 240);
    u.cursor         = Color::rgb(255, 255, 255);
    u.selection      = Color::rgb(52, 58, 72, 180);
    u.line_highlight = Color::rgb(23, 25, 31);
    u.gutter_text    = Color::rgb(96, 102, 118);
    u.gutter_active  = Color::rgb(255, 255, 255);
    u.scrollbar      = Color::rgb(64, 70, 84, 180);
    u.dirty_dot      = Color::rgb(235, 235, 240);
    return u;
}

void init_language_palettes(Theme& t) {
    auto set = [&](LanguageId id, SyntaxColors sc) {
        t.languages[static_cast<size_t>(id)] = sc;
    };

    set(LanguageId::Plain, {
        Color::rgb(255, 255, 255), Color::rgb(255, 255, 255), Color::rgb(255, 255, 255),
        Color::rgb(255, 255, 255), Color::rgb(255, 255, 255), Color::rgb(210, 214, 220),
        Color::rgb(210, 214, 220), Color::rgb(120, 126, 138), Color::rgb(220, 224, 230),
        Color::rgb(190, 196, 206)
    });

    set(LanguageId::Cpp, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(78, 201, 176), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(165, 165, 172),
        Color::rgb(212, 212, 212)
    });

    set(LanguageId::C, {
        Color::rgb(255, 255, 255), Color::rgb(97, 175, 239), Color::rgb(198, 120, 221),
        Color::rgb(229, 192, 123), Color::rgb(86, 182, 194), Color::rgb(152, 195, 121),
        Color::rgb(209, 154, 102), Color::rgb(112, 122, 138), Color::rgb(224, 108, 117),
        Color::rgb(195, 200, 212)
    });

    set(LanguageId::Asm, {
        Color::rgb(255, 255, 255), Color::rgb(122, 162, 247), Color::rgb(247, 118, 142),
        Color::rgb(224, 175, 104), Color::rgb(125, 207, 255), Color::rgb(158, 206, 106),
        Color::rgb(255, 158, 100), Color::rgb(114, 122, 142), Color::rgb(187, 154, 247),
        Color::rgb(192, 202, 245)
    });

    set(LanguageId::Rust, {
        Color::rgb(255, 255, 255), Color::rgb(255, 137, 100), Color::rgb(199, 146, 234),
        Color::rgb(130, 170, 255), Color::rgb(255, 203, 107), Color::rgb(195, 232, 141),
        Color::rgb(247, 140, 108), Color::rgb(113, 124, 140), Color::rgb(137, 221, 255),
        Color::rgb(212, 216, 224)
    });

    set(LanguageId::Zig, {
        Color::rgb(255, 255, 255), Color::rgb(247, 164, 29), Color::rgb(236, 114, 121),
        Color::rgb(102, 217, 239), Color::rgb(166, 226, 46), Color::rgb(230, 219, 116),
        Color::rgb(174, 129, 255), Color::rgb(117, 122, 136), Color::rgb(253, 151, 31),
        Color::rgb(220, 224, 230)
    });

    set(LanguageId::Go, {
        Color::rgb(255, 255, 255), Color::rgb(0, 173, 216), Color::rgb(199, 146, 234),
        Color::rgb(128, 203, 196), Color::rgb(255, 203, 107), Color::rgb(195, 232, 141),
        Color::rgb(247, 140, 108), Color::rgb(112, 122, 138), Color::rgb(137, 221, 255),
        Color::rgb(210, 214, 222)
    });

    set(LanguageId::Java, {
        Color::rgb(255, 255, 255), Color::rgb(204, 120, 50), Color::rgb(198, 120, 221),
        Color::rgb(104, 151, 187), Color::rgb(255, 198, 109), Color::rgb(106, 135, 89),
        Color::rgb(104, 151, 187), Color::rgb(128, 128, 128), Color::rgb(187, 181, 41),
        Color::rgb(210, 214, 222)
    });

    set(LanguageId::CSharp, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(216, 160, 223),
        Color::rgb(78, 201, 176), Color::rgb(220, 220, 170), Color::rgb(214, 157, 133),
        Color::rgb(181, 206, 168), Color::rgb(87, 166, 74), Color::rgb(155, 155, 155),
        Color::rgb(212, 212, 212)
    });

    set(LanguageId::Swift, {
        Color::rgb(255, 255, 255), Color::rgb(252, 95, 163), Color::rgb(252, 95, 163),
        Color::rgb(158, 241, 221), Color::rgb(103, 183, 164), Color::rgb(252, 106, 93),
        Color::rgb(208, 191, 105), Color::rgb(108, 121, 134), Color::rgb(253, 143, 63),
        Color::rgb(215, 218, 224)
    });

    set(LanguageId::Kotlin, {
        Color::rgb(255, 255, 255), Color::rgb(204, 120, 50), Color::rgb(199, 146, 234),
        Color::rgb(130, 170, 255), Color::rgb(255, 198, 109), Color::rgb(152, 195, 121),
        Color::rgb(104, 151, 187), Color::rgb(122, 128, 140), Color::rgb(187, 181, 41),
        Color::rgb(210, 214, 222)
    });

    set(LanguageId::ObjC, {
        Color::rgb(255, 255, 255), Color::rgb(252, 95, 163), Color::rgb(197, 134, 192),
        Color::rgb(111, 211, 198), Color::rgb(161, 194, 255), Color::rgb(252, 106, 93),
        Color::rgb(208, 191, 105), Color::rgb(110, 122, 136), Color::rgb(253, 143, 63),
        Color::rgb(212, 216, 224)
    });

    set(LanguageId::Python, {
        Color::rgb(255, 255, 255), Color::rgb(86, 182, 194), Color::rgb(198, 120, 221),
        Color::rgb(229, 192, 123), Color::rgb(97, 175, 239), Color::rgb(152, 195, 121),
        Color::rgb(209, 154, 102), Color::rgb(110, 118, 132), Color::rgb(224, 108, 117),
        Color::rgb(210, 214, 222)
    });

    set(LanguageId::JavaScript, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(78, 201, 176), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(156, 220, 254),
        Color::rgb(212, 212, 212)
    });

    set(LanguageId::TypeScript, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(78, 201, 176), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(156, 220, 254),
        Color::rgb(212, 212, 212)
    });

    set(LanguageId::Php, {
        Color::rgb(255, 255, 255), Color::rgb(137, 180, 250), Color::rgb(203, 166, 247),
        Color::rgb(148, 226, 213), Color::rgb(249, 226, 175), Color::rgb(166, 227, 161),
        Color::rgb(250, 179, 135), Color::rgb(116, 124, 142), Color::rgb(243, 139, 168),
        Color::rgb(205, 214, 244)
    });

    set(LanguageId::Ruby, {
        Color::rgb(255, 255, 255), Color::rgb(243, 139, 168), Color::rgb(203, 166, 247),
        Color::rgb(249, 226, 175), Color::rgb(137, 180, 250), Color::rgb(166, 227, 161),
        Color::rgb(250, 179, 135), Color::rgb(116, 124, 142), Color::rgb(148, 226, 213),
        Color::rgb(205, 214, 244)
    });

    set(LanguageId::Lua, {
        Color::rgb(255, 255, 255), Color::rgb(122, 162, 247), Color::rgb(187, 154, 247),
        Color::rgb(115, 218, 202), Color::rgb(125, 207, 255), Color::rgb(158, 206, 106),
        Color::rgb(255, 158, 100), Color::rgb(112, 120, 140), Color::rgb(247, 118, 142),
        Color::rgb(192, 202, 245)
    });

    set(LanguageId::Perl, {
        Color::rgb(255, 255, 255), Color::rgb(116, 199, 236), Color::rgb(203, 166, 247),
        Color::rgb(249, 226, 175), Color::rgb(137, 180, 250), Color::rgb(166, 227, 161),
        Color::rgb(250, 179, 135), Color::rgb(116, 124, 142), Color::rgb(243, 139, 168),
        Color::rgb(205, 214, 244)
    });

    set(LanguageId::Html, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(156, 220, 254), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(128, 128, 128),
        Color::rgb(160, 166, 178)
    });

    set(LanguageId::Css, {
        Color::rgb(255, 255, 255), Color::rgb(215, 186, 125), Color::rgb(197, 134, 192),
        Color::rgb(156, 220, 254), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(197, 134, 192),
        Color::rgb(200, 206, 216)
    });

    set(LanguageId::Sql, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(78, 201, 176), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(155, 155, 155),
        Color::rgb(208, 212, 220)
    });

    set(LanguageId::Shell, {
        Color::rgb(255, 255, 255), Color::rgb(122, 162, 247), Color::rgb(187, 154, 247),
        Color::rgb(115, 218, 202), Color::rgb(125, 207, 255), Color::rgb(158, 206, 106),
        Color::rgb(255, 158, 100), Color::rgb(110, 118, 132), Color::rgb(247, 118, 142),
        Color::rgb(200, 204, 214)
    });

    set(LanguageId::PowerShell, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(78, 201, 176), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(156, 220, 254),
        Color::rgb(208, 214, 224)
    });

    set(LanguageId::Batch, {
        Color::rgb(255, 255, 255), Color::rgb(97, 175, 239), Color::rgb(198, 120, 221),
        Color::rgb(229, 192, 123), Color::rgb(86, 182, 194), Color::rgb(152, 195, 121),
        Color::rgb(209, 154, 102), Color::rgb(110, 118, 132), Color::rgb(224, 108, 117),
        Color::rgb(200, 204, 214)
    });

    set(LanguageId::AppleScript, {
        Color::rgb(255, 255, 255), Color::rgb(137, 180, 250), Color::rgb(203, 166, 247),
        Color::rgb(148, 226, 213), Color::rgb(249, 226, 175), Color::rgb(166, 227, 161),
        Color::rgb(250, 179, 135), Color::rgb(116, 124, 142), Color::rgb(243, 139, 168),
        Color::rgb(205, 214, 244)
    });

    set(LanguageId::CMake, {
        Color::rgb(255, 255, 255), Color::rgb(97, 175, 239), Color::rgb(198, 120, 221),
        Color::rgb(229, 192, 123), Color::rgb(125, 207, 255), Color::rgb(152, 195, 121),
        Color::rgb(209, 154, 102), Color::rgb(110, 118, 132), Color::rgb(224, 108, 117),
        Color::rgb(200, 204, 214)
    });

    set(LanguageId::Makefile, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(156, 220, 254), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(229, 192, 123),
        Color::rgb(200, 204, 214)
    });

    set(LanguageId::Dockerfile, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(156, 220, 254), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(229, 192, 123),
        Color::rgb(200, 204, 214)
    });

    set(LanguageId::Json, {
        Color::rgb(255, 255, 255), Color::rgb(125, 207, 255), Color::rgb(187, 154, 247),
        Color::rgb(125, 207, 255), Color::rgb(125, 207, 255), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(110, 118, 132), Color::rgb(187, 154, 247),
        Color::rgb(190, 196, 208)
    });

    set(LanguageId::Yaml, {
        Color::rgb(255, 255, 255), Color::rgb(125, 207, 255), Color::rgb(187, 154, 247),
        Color::rgb(115, 218, 202), Color::rgb(224, 175, 104), Color::rgb(158, 206, 106),
        Color::rgb(255, 158, 100), Color::rgb(110, 118, 132), Color::rgb(247, 118, 142),
        Color::rgb(195, 200, 210)
    });

    set(LanguageId::Toml, {
        Color::rgb(255, 255, 255), Color::rgb(125, 207, 255), Color::rgb(187, 154, 247),
        Color::rgb(224, 175, 104), Color::rgb(115, 218, 202), Color::rgb(158, 206, 106),
        Color::rgb(255, 158, 100), Color::rgb(110, 118, 132), Color::rgb(247, 118, 142),
        Color::rgb(195, 200, 210)
    });

    set(LanguageId::Xml, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(156, 220, 254), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(155, 155, 155),
        Color::rgb(165, 170, 182)
    });

    set(LanguageId::Ini, {
        Color::rgb(255, 255, 255), Color::rgb(125, 207, 255), Color::rgb(187, 154, 247),
        Color::rgb(224, 175, 104), Color::rgb(115, 218, 202), Color::rgb(158, 206, 106),
        Color::rgb(255, 158, 100), Color::rgb(110, 118, 132), Color::rgb(247, 118, 142),
        Color::rgb(195, 200, 210)
    });

    set(LanguageId::Glsl, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(78, 201, 176), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(155, 155, 155),
        Color::rgb(212, 212, 212)
    });

    set(LanguageId::Hlsl, {
        Color::rgb(255, 255, 255), Color::rgb(86, 156, 214), Color::rgb(197, 134, 192),
        Color::rgb(78, 201, 176), Color::rgb(220, 220, 170), Color::rgb(206, 145, 120),
        Color::rgb(181, 206, 168), Color::rgb(106, 153, 85), Color::rgb(155, 155, 155),
        Color::rgb(212, 212, 212)
    });

    set(LanguageId::Markdown, {
        Color::rgb(255, 255, 255), Color::rgb(125, 207, 255), Color::rgb(187, 154, 247),
        Color::rgb(115, 218, 202), Color::rgb(224, 175, 104), Color::rgb(158, 206, 106),
        Color::rgb(255, 158, 100), Color::rgb(130, 138, 152), Color::rgb(224, 175, 104),
        Color::rgb(190, 196, 208)
    });
}

}

Theme Theme::obsidian_default() {
    Theme t{};
    t.ui = base_obsidian_ui();
    init_language_palettes(t);
    return t;
}

Theme Theme::slate_gray() {
    Theme t = obsidian_default();
    t.ui.bg_editor      = Color::rgb(24, 26, 31);
    t.ui.bg_sidebar     = Color::rgb(30, 32, 38);
    t.ui.bg_titlebar    = Color::rgb(34, 37, 44);
    t.ui.bg_statusbar   = Color::rgb(34, 37, 44);
    t.ui.bg_panel       = Color::rgb(38, 42, 50);
    t.ui.bg_hover       = Color::rgb(48, 53, 64);
    t.ui.bg_active      = Color::rgb(58, 64, 77);
    t.ui.border         = Color::rgb(56, 61, 72);
    t.ui.line_highlight = Color::rgb(32, 35, 42);
    t.ui.selection      = Color::rgb(68, 76, 94, 185);
    return t;
}

Theme Theme::monochrome() {
    Theme t = obsidian_default();
    for (auto& sc : t.languages) {
        sc.plain    = Color::rgb(255, 255, 255);
        sc.keyword  = Color::rgb(232, 232, 232);
        sc.control  = Color::rgb(245, 245, 245);
        sc.type     = Color::rgb(210, 210, 210);
        sc.function = Color::rgb(255, 255, 255);
        sc.string   = Color::rgb(185, 185, 185);
        sc.number   = Color::rgb(205, 205, 205);
        sc.comment  = Color::rgb(112, 114, 120);
        sc.preproc  = Color::rgb(175, 175, 175);
        sc.op       = Color::rgb(195, 195, 195);
    }
    return t;
}

std::string_view language_name(LanguageId lang) {
    switch (lang) {
        case LanguageId::Plain: return "Plain Text";
        case LanguageId::Cpp: return "C++";
        case LanguageId::C: return "C";
        case LanguageId::Asm: return "Assembly";
        case LanguageId::Rust: return "Rust";
        case LanguageId::Zig: return "Zig";
        case LanguageId::Go: return "Go";
        case LanguageId::Java: return "Java";
        case LanguageId::CSharp: return "C#";
        case LanguageId::Swift: return "Swift";
        case LanguageId::Kotlin: return "Kotlin";
        case LanguageId::ObjC: return "Objective-C";
        case LanguageId::Python: return "Python";
        case LanguageId::JavaScript: return "JavaScript";
        case LanguageId::TypeScript: return "TypeScript";
        case LanguageId::Php: return "PHP";
        case LanguageId::Ruby: return "Ruby";
        case LanguageId::Lua: return "Lua";
        case LanguageId::Perl: return "Perl";
        case LanguageId::Html: return "HTML";
        case LanguageId::Css: return "CSS";
        case LanguageId::Sql: return "SQL";
        case LanguageId::Shell: return "Shell / Bash";
        case LanguageId::PowerShell: return "PowerShell";
        case LanguageId::Batch: return "Batch / CMD";
        case LanguageId::AppleScript: return "AppleScript";
        case LanguageId::CMake: return "CMake";
        case LanguageId::Makefile: return "Makefile";
        case LanguageId::Dockerfile: return "Dockerfile";
        case LanguageId::Json: return "JSON";
        case LanguageId::Yaml: return "YAML";
        case LanguageId::Toml: return "TOML";
        case LanguageId::Xml: return "XML";
        case LanguageId::Ini: return "INI / Config";
        case LanguageId::Glsl: return "GLSL";
        case LanguageId::Hlsl: return "HLSL";
        case LanguageId::Markdown: return "Markdown";
        default: return "Plain Text";
    }
}

const std::array<UiColorField, 19>& ui_color_fields() {
    static const std::array<UiColorField, 19> fields{{
        {"bg_editor", "Editor Background", &UiTheme::bg_editor},
        {"bg_sidebar", "Sidebar Background", &UiTheme::bg_sidebar},
        {"bg_titlebar", "Titlebar Background", &UiTheme::bg_titlebar},
        {"bg_statusbar", "Statusbar Background", &UiTheme::bg_statusbar},
        {"bg_panel", "Panel Background", &UiTheme::bg_panel},
        {"bg_hover", "Hover Surface", &UiTheme::bg_hover},
        {"bg_active", "Active Surface", &UiTheme::bg_active},
        {"border", "Border", &UiTheme::border},
        {"text_primary", "Primary Text", &UiTheme::text_primary},
        {"text_secondary", "Secondary Text", &UiTheme::text_secondary},
        {"text_muted", "Muted Text", &UiTheme::text_muted},
        {"accent", "Accent", &UiTheme::accent},
        {"cursor", "Cursor", &UiTheme::cursor},
        {"selection", "Selection", &UiTheme::selection},
        {"line_highlight", "Line Highlight", &UiTheme::line_highlight},
        {"gutter_text", "Gutter Text", &UiTheme::gutter_text},
        {"gutter_active", "Gutter Active", &UiTheme::gutter_active},
        {"scrollbar", "Scrollbar", &UiTheme::scrollbar},
        {"dirty_dot", "Unsaved Indicator", &UiTheme::dirty_dot}
    }};
    return fields;
}

}
