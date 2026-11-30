#include "core/config.hpp"

#include "platform/platform.hpp"

#include <charconv>
#include <fstream>
#include <string>
#include <string_view>

namespace alya {

namespace {

std::filesystem::path config_file_path() {
    return platform::config_directory() / "alya.cfg";
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
        s.remove_suffix(1);
    }
    return s;
}

bool parse_bool(std::string_view val) {
    return val == "1" || val == "true";
}

std::string lang_key(LanguageId lang) {
    switch (lang) {
        case LanguageId::Plain: return "plain";
        case LanguageId::Cpp: return "cpp";
        case LanguageId::C: return "c";
        case LanguageId::Asm: return "asm";
        case LanguageId::Rust: return "rust";
        case LanguageId::Zig: return "zig";
        case LanguageId::Go: return "go";
        case LanguageId::Java: return "java";
        case LanguageId::CSharp: return "csharp";
        case LanguageId::Swift: return "swift";
        case LanguageId::Kotlin: return "kotlin";
        case LanguageId::ObjC: return "objc";
        case LanguageId::Python: return "python";
        case LanguageId::JavaScript: return "javascript";
        case LanguageId::TypeScript: return "typescript";
        case LanguageId::Php: return "php";
        case LanguageId::Ruby: return "ruby";
        case LanguageId::Lua: return "lua";
        case LanguageId::Perl: return "perl";
        case LanguageId::Html: return "html";
        case LanguageId::Css: return "css";
        case LanguageId::Sql: return "sql";
        case LanguageId::Shell: return "shell";
        case LanguageId::PowerShell: return "powershell";
        case LanguageId::Batch: return "batch";
        case LanguageId::AppleScript: return "applescript";
        case LanguageId::CMake: return "cmake";
        case LanguageId::Makefile: return "makefile";
        case LanguageId::Dockerfile: return "dockerfile";
        case LanguageId::Json: return "json";
        case LanguageId::Yaml: return "yaml";
        case LanguageId::Toml: return "toml";
        case LanguageId::Xml: return "xml";
        case LanguageId::Ini: return "ini";
        case LanguageId::Glsl: return "glsl";
        case LanguageId::Hlsl: return "hlsl";
        case LanguageId::Markdown: return "markdown";
        default: return "plain";
    }
}

void write_syntax(std::ofstream& out, std::string_view prefix, const SyntaxColors& sc) {
    out << prefix << ".plain=" << sc.plain.to_hex() << "\n";
    out << prefix << ".keyword=" << sc.keyword.to_hex() << "\n";
    out << prefix << ".control=" << sc.control.to_hex() << "\n";
    out << prefix << ".type=" << sc.type.to_hex() << "\n";
    out << prefix << ".function=" << sc.function.to_hex() << "\n";
    out << prefix << ".string=" << sc.string.to_hex() << "\n";
    out << prefix << ".number=" << sc.number.to_hex() << "\n";
    out << prefix << ".comment=" << sc.comment.to_hex() << "\n";
    out << prefix << ".preproc=" << sc.preproc.to_hex() << "\n";
    out << prefix << ".op=" << sc.op.to_hex() << "\n";
}

void apply_syntax_key(SyntaxColors& sc, std::string_view field, Color c) {
    if (field == "plain") sc.plain = c;
    else if (field == "keyword") sc.keyword = c;
    else if (field == "control") sc.control = c;
    else if (field == "type") sc.type = c;
    else if (field == "function") sc.function = c;
    else if (field == "string") sc.string = c;
    else if (field == "number") sc.number = c;
    else if (field == "comment") sc.comment = c;
    else if (field == "preproc") sc.preproc = c;
    else if (field == "op") sc.op = c;
}

}

AppConfig load_config() {
    AppConfig cfg{};
    std::ifstream in(config_file_path());
    if (!in.is_open()) {
        return cfg;
    }

    std::string line;
    while (std::getline(in, line)) {
        std::string_view sv = trim(line);
        if (sv.empty()) continue;
        size_t eq = sv.find('=');
        if (eq == std::string_view::npos) continue;
        std::string_view key = trim(sv.substr(0, eq));
        std::string_view val = trim(sv.substr(eq + 1));

        if (key == "font_size") {
            float v = cfg.font_size;
            auto res = std::from_chars(val.data(), val.data() + val.size(), v);
            if (res.ec == std::errc() && v >= 10.0f && v <= 28.0f) cfg.font_size = v;
        } else if (key == "line_height") {
            float v = cfg.line_height;
            auto res = std::from_chars(val.data(), val.data() + val.size(), v);
            if (res.ec == std::errc() && v >= 1.15f && v <= 2.0f) cfg.line_height = v;
        } else if (key == "sidebar_width") {
            float v = cfg.sidebar_width;
            auto res = std::from_chars(val.data(), val.data() + val.size(), v);
            if (res.ec == std::errc() && v >= 160.0f && v <= 520.0f) cfg.sidebar_width = v;
        } else if (key == "animation_speed") {
            float v = cfg.animation_speed;
            auto res = std::from_chars(val.data(), val.data() + val.size(), v);
            if (res.ec == std::errc() && v >= 0.4f && v <= 3.0f) cfg.animation_speed = v;
        } else if (key == "sidebar_visible") {
            cfg.sidebar_visible = parse_bool(val);
        } else if (key == "animations_enabled") {
            cfg.animations_enabled = parse_bool(val);
        } else if (key == "caret_blink") {
            cfg.caret_blink = parse_bool(val);
        } else if (key == "smooth_scroll") {
            cfg.smooth_scroll = parse_bool(val);
        } else if (key == "show_line_numbers") {
            cfg.show_line_numbers = parse_bool(val);
        } else if (key == "highlight_active_line") {
            cfg.highlight_active_line = parse_bool(val);
        } else if (key == "auto_indent") {
            cfg.auto_indent = parse_bool(val);
        } else if (key == "auto_close_pairs") {
            cfg.auto_close_pairs = parse_bool(val);
        } else if (key == "show_statusbar") {
            cfg.show_statusbar = parse_bool(val);
        } else if (key == "tab_size") {
            int v = cfg.tab_size;
            auto res = std::from_chars(val.data(), val.data() + val.size(), v);
            if (res.ec == std::errc() && v >= 1 && v <= 8) cfg.tab_size = v;
        } else if (key == "last_workspace") {
            cfg.last_workspace = std::string(val);
        } else if (key.starts_with("ui.")) {
            std::string_view ukey = key.substr(3);
            Color c{};
            if (Color::from_hex(val, c)) {
                for (const auto& f : ui_color_fields()) {
                    if (ukey == f.key) {
                        cfg.theme.ui.*(f.member) = c;
                        break;
                    }
                }
            }
        } else if (key.starts_with("syn.")) {
            std::string_view rest = key.substr(4);
            size_t dot = rest.find('.');
            if (dot != std::string_view::npos) {
                std::string_view lk = rest.substr(0, dot);
                std::string_view fk = rest.substr(dot + 1);
                Color c{};
                if (Color::from_hex(val, c)) {
                    for (size_t i = 0; i < static_cast<size_t>(LanguageId::Count); ++i) {
                        auto id = static_cast<LanguageId>(i);
                        if (lk == lang_key(id)) {
                            apply_syntax_key(cfg.theme.syntax_for(id), fk, c);
                            break;
                        }
                    }
                }
            }
        }
    }
    return cfg;
}

bool save_config(const AppConfig& cfg) {
    std::ofstream out(config_file_path(), std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "font_size=" << cfg.font_size << "\n";
    out << "line_height=" << cfg.line_height << "\n";
    out << "sidebar_width=" << cfg.sidebar_width << "\n";
    out << "sidebar_visible=" << (cfg.sidebar_visible ? "1" : "0") << "\n";
    out << "animations_enabled=" << (cfg.animations_enabled ? "1" : "0") << "\n";
    out << "animation_speed=" << cfg.animation_speed << "\n";
    out << "caret_blink=" << (cfg.caret_blink ? "1" : "0") << "\n";
    out << "smooth_scroll=" << (cfg.smooth_scroll ? "1" : "0") << "\n";
    out << "show_line_numbers=" << (cfg.show_line_numbers ? "1" : "0") << "\n";
    out << "highlight_active_line=" << (cfg.highlight_active_line ? "1" : "0") << "\n";
    out << "auto_indent=" << (cfg.auto_indent ? "1" : "0") << "\n";
    out << "auto_close_pairs=" << (cfg.auto_close_pairs ? "1" : "0") << "\n";
    out << "show_statusbar=" << (cfg.show_statusbar ? "1" : "0") << "\n";
    out << "tab_size=" << cfg.tab_size << "\n";
    out << "last_workspace=" << cfg.last_workspace << "\n";

    for (const auto& f : ui_color_fields()) {
        out << "ui." << f.key << "=" << (cfg.theme.ui.*(f.member)).to_hex() << "\n";
    }

    for (size_t i = 0; i < static_cast<size_t>(LanguageId::Count); ++i) {
        auto id = static_cast<LanguageId>(i);
        write_syntax(out, "syn." + lang_key(id), cfg.theme.syntax_for(id));
    }

    return out.good();
}

}
