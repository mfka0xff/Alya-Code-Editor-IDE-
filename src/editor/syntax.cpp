#include "editor/syntax.hpp"

#include "editor/document.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>

namespace alya {

namespace {

std::string lower_ascii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

template <size_t N>
bool in_array(std::string_view word, const std::array<const char*, N>& arr) {
    for (size_t i = 0; i < N; ++i) {
        if (word == arr[i]) {
            return true;
        }
    }
    return false;
}

bool is_ident_start(char c) {
    unsigned char u = static_cast<unsigned char>(c);
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '_';
}

bool is_ident_char(char c) {
    unsigned char u = static_cast<unsigned char>(c);
    return is_ident_start(c) || (u >= '0' && u <= '9');
}

bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

bool is_hex_digit(char c) {
    return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

void push_span(std::vector<TokenSpan>& out, size_t start, size_t len, TokenKind kind) {
    if (len == 0) return;
    if (!out.empty() && out.back().kind == kind &&
        out.back().start + out.back().length == start) {
        out.back().length += static_cast<uint32_t>(len);
        return;
    }
    out.push_back(TokenSpan{static_cast<uint32_t>(start), static_cast<uint32_t>(len), kind});
}

constexpr std::array<const char*, 66> kCppKeywords{
    "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor",
    "class", "compl", "concept", "const", "consteval", "constexpr", "constinit",
    "const_cast", "decltype", "default", "delete", "dynamic_cast", "enum",
    "explicit", "export", "extern", "false", "friend", "inline", "mutable",
    "namespace", "new", "noexcept", "not", "nullptr", "operator", "or",
    "private", "protected", "public", "register", "reinterpret_cast", "requires",
    "sizeof", "static", "static_assert", "static_cast", "struct", "template",
    "this", "thread_local", "true", "typedef", "typeid", "typename", "union",
    "using", "virtual", "volatile", "xor", "final", "override", "import",
    "module", "co_await", "co_return", "co_yield", "noinline"
};

constexpr std::array<const char*, 16> kCppControl{
    "break", "case", "catch", "continue", "do", "else", "for", "goto",
    "if", "return", "switch", "throw", "try", "while", "when", "then"
};

constexpr std::array<const char*, 34> kCppTypes{
    "bool", "char", "char8_t", "char16_t", "char32_t", "double", "float",
    "int", "long", "short", "signed", "unsigned", "void", "wchar_t",
    "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t",
    "uint32_t", "uint64_t", "size_t", "ptrdiff_t", "intptr_t", "uintptr_t",
    "string", "string_view", "vector", "array", "span", "optional",
    "unique_ptr", "shared_ptr"
};

constexpr std::array<const char*, 22> kCKeywords{
    "auto", "const", "default", "enum", "extern", "inline", "register",
    "restrict", "sizeof", "static", "struct", "typedef", "union", "volatile",
    "_Alignas", "_Alignof", "_Atomic", "_Generic", "_Noreturn", "_Static_assert",
    "true", "false"
};

constexpr std::array<const char*, 12> kCControl{
    "break", "case", "continue", "do", "else", "for", "goto", "if",
    "return", "switch", "while", "NULL"
};

constexpr std::array<const char*, 24> kCTypes{
    "void", "char", "short", "int", "long", "float", "double", "signed",
    "unsigned", "_Bool", "_Complex", "size_t", "ssize_t", "ptrdiff_t",
    "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t",
    "uint32_t", "uint64_t", "FILE", "bool"
};

constexpr std::array<const char*, 48> kAsmInstructions{
    "mov", "movzx", "movsx", "movsxd", "lea", "push", "pop", "add", "sub",
    "adc", "sbb", "inc", "dec", "mul", "imul", "div", "idiv", "neg", "not",
    "and", "or", "xor", "shl", "shr", "sal", "sar", "rol", "ror", "cmp",
    "test", "nop", "hlt", "xchg", "bswap", "cdq", "cqo", "cbw", "cwde",
    "cmovz", "cmovnz", "sete", "setne", "rep", "movsb", "movsq", "stosb",
    "stosq", "vmovaps"
};

constexpr std::array<const char*, 24> kAsmControl{
    "jmp", "je", "jne", "jz", "jnz", "jg", "jge", "jl", "jle", "ja",
    "jae", "jb", "jbe", "js", "jns", "jc", "jnc", "call", "ret", "retn",
    "syscall", "sysenter", "int", "loop"
};

constexpr std::array<const char*, 48> kAsmRegisters{
    "rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rsp", "rbp",
    "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15",
    "eax", "ebx", "ecx", "edx", "esi", "edi", "esp", "ebp",
    "ax", "bx", "cx", "dx", "al", "ah", "bl", "cl", "dl",
    "cs", "ds", "es", "fs", "gs", "ss", "rip", "eip",
    "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "sp"
};

constexpr std::array<const char*, 16> kAsmDirectives{
    "section", "segment", "global", "extern", "bits", "default", "rel",
    "db", "dw", "dd", "dq", "resb", "resw", "resd", "resq", "equ"
};

constexpr std::array<const char*, 28> kRustKeywords{
    "as", "async", "await", "const", "crate", "dyn", "enum", "extern",
    "false", "fn", "impl", "in", "let", "mod", "move", "mut", "pub",
    "ref", "self", "Self", "static", "struct", "super", "trait", "true",
    "type", "unsafe", "use"
};

constexpr std::array<const char*, 11> kRustControl{
    "break", "continue", "else", "for", "if", "loop", "match", "return",
    "where", "while", "yield"
};

constexpr std::array<const char*, 24> kRustTypes{
    "bool", "char", "str", "i8", "i16", "i32", "i64", "i128", "isize",
    "u8", "u16", "u32", "u64", "u128", "usize", "f32", "f64",
    "String", "Vec", "Option", "Result", "Box", "Rc", "Arc"
};

constexpr std::array<const char*, 30> kZigKeywords{
    "addrspace", "align", "allowzero", "and", "anyframe", "anytype", "asm",
    "async", "await", "comptime", "const", "enum", "error", "export",
    "extern", "fn", "inline", "linksection", "noalias", "nosuspend",
    "opaque", "or", "packed", "pub", "struct", "test", "threadlocal",
    "union", "usingnamespace", "var"
};

constexpr std::array<const char*, 16> kZigControl{
    "break", "catch", "continue", "defer", "else", "errdefer", "for",
    "if", "orelse", "resume", "return", "suspend", "switch", "try",
    "unreachable", "while"
};

constexpr std::array<const char*, 24> kZigTypes{
    "bool", "void", "noreturn", "type", "anyerror", "comptime_int",
    "comptime_float", "i8", "i16", "i32", "i64", "i128", "isize",
    "u8", "u16", "u32", "u64", "u128", "usize", "f16", "f32", "f64",
    "true", "false"
};

constexpr std::array<const char*, 20> kGoKeywords{
    "chan", "const", "default", "false", "func", "import", "interface",
    "map", "nil", "package", "range", "struct", "true", "type", "var",
    "iota", "make", "new", "len", "cap"
};

constexpr std::array<const char*, 12> kGoControl{
    "break", "case", "continue", "defer", "else", "fallthrough", "for",
    "go", "goto", "if", "return", "select"
};

constexpr std::array<const char*, 22> kGoTypes{
    "bool", "byte", "complex64", "complex128", "error", "float32", "float64",
    "int", "int8", "int16", "int32", "int64", "rune", "string",
    "uint", "uint8", "uint16", "uint32", "uint64", "uintptr", "any", "comparable"
};

constexpr std::array<const char*, 28> kJavaKeywords{
    "abstract", "assert", "class", "const", "default", "enum", "extends",
    "false", "final", "implements", "import", "instanceof", "interface",
    "native", "new", "null", "package", "private", "protected", "public",
    "record", "sealed", "static", "super", "synchronized", "this", "true", "var"
};

constexpr std::array<const char*, 14> kJavaControl{
    "break", "case", "catch", "continue", "do", "else", "finally",
    "for", "if", "return", "switch", "throw", "try", "while"
};

constexpr std::array<const char*, 18> kJavaTypes{
    "boolean", "byte", "char", "double", "float", "int", "long", "short",
    "void", "String", "Object", "List", "Map", "Set", "Integer", "Long",
    "Optional", "System"
};

constexpr std::array<const char*, 36> kCSharpKeywords{
    "abstract", "as", "async", "await", "base", "class", "const", "delegate",
    "enum", "event", "explicit", "extern", "false", "fixed", "implicit",
    "in", "interface", "internal", "is", "lock", "namespace", "new", "null",
    "operator", "out", "override", "params", "private", "protected", "public",
    "readonly", "record", "ref", "sealed", "static", "struct"
};

constexpr std::array<const char*, 16> kCSharpControl{
    "break", "case", "catch", "continue", "do", "else", "finally", "for",
    "foreach", "goto", "if", "return", "switch", "throw", "try", "while"
};

constexpr std::array<const char*, 20> kCSharpTypes{
    "bool", "byte", "char", "decimal", "double", "dynamic", "float", "int",
    "long", "object", "sbyte", "short", "string", "uint", "ulong", "ushort",
    "var", "void", "List", "Task"
};

constexpr std::array<const char*, 30> kSwiftKeywords{
    "actor", "as", "associatedtype", "async", "await", "class", "deinit",
    "enum", "extension", "false", "fileprivate", "func", "import", "init",
    "inout", "internal", "is", "let", "mutating", "nil", "open", "operator",
    "override", "private", "protocol", "public", "self", "struct", "true", "var"
};

constexpr std::array<const char*, 14> kSwiftControl{
    "break", "case", "catch", "continue", "defer", "do", "else", "for",
    "guard", "if", "return", "switch", "throw", "while"
};

constexpr std::array<const char*, 16> kSwiftTypes{
    "Any", "AnyObject", "Bool", "Character", "Double", "Float", "Int",
    "Int32", "Int64", "Optional", "Result", "Set", "String", "UInt", "Void", "Array"
};

constexpr std::array<const char*, 28> kKotlinKeywords{
    "abstract", "annotation", "as", "by", "class", "companion", "const",
    "constructor", "data", "enum", "false", "fun", "import", "in", "init",
    "interface", "internal", "is", "lateinit", "null", "object", "open",
    "override", "package", "private", "public", "true", "val"
};

constexpr std::array<const char*, 14> kKotlinControl{
    "break", "catch", "continue", "do", "else", "finally", "for", "if",
    "return", "suspend", "throw", "try", "when", "while"
};

constexpr std::array<const char*, 16> kKotlinTypes{
    "Any", "Boolean", "Byte", "Char", "Double", "Float", "Int", "List",
    "Long", "Map", "Nothing", "Pair", "Set", "Short", "String", "Unit"
};

constexpr std::array<const char*, 24> kPythonKeywords{
    "and", "as", "assert", "async", "await", "class", "def", "del",
    "False", "from", "global", "import", "in", "is", "lambda", "None",
    "nonlocal", "not", "or", "pass", "True", "with", "self", "cls"
};

constexpr std::array<const char*, 14> kPythonControl{
    "break", "case", "continue", "elif", "else", "except", "finally",
    "for", "if", "match", "raise", "return", "try", "while"
};

constexpr std::array<const char*, 18> kPythonTypes{
    "int", "float", "str", "bool", "list", "dict", "set", "tuple",
    "bytes", "bytearray", "object", "type", "range", "len", "print",
    "enumerate", "zip", "Exception"
};

constexpr std::array<const char*, 32> kJsKeywords{
    "as", "async", "await", "class", "const", "debugger", "default", "delete",
    "enum", "export", "extends", "false", "from", "function", "get", "implements",
    "import", "in", "instanceof", "interface", "let", "new", "null", "of",
    "private", "public", "set", "static", "super", "this", "true", "var"
};

constexpr std::array<const char*, 16> kJsControl{
    "break", "case", "catch", "continue", "do", "else", "finally", "for",
    "if", "return", "switch", "throw", "try", "typeof", "void", "while"
};

constexpr std::array<const char*, 18> kJsTypes{
    "Array", "Boolean", "Date", "Error", "Function", "JSON", "Map", "Math",
    "Number", "Object", "Promise", "RegExp", "Set", "String", "Symbol",
    "any", "boolean", "string"
};

constexpr std::array<const char*, 24> kPhpKeywords{
    "abstract", "and", "array", "as", "callable", "class", "clone", "const",
    "echo", "extends", "false", "final", "fn", "function", "global",
    "implements", "include", "interface", "namespace", "new", "null",
    "private", "public", "true"
};

constexpr std::array<const char*, 16> kPhpControl{
    "break", "case", "catch", "continue", "default", "do", "else", "elseif",
    "finally", "for", "foreach", "if", "match", "return", "switch", "while"
};

constexpr std::array<const char*, 24> kRubyKeywords{
    "alias", "and", "begin", "class", "def", "defined?", "end", "ensure",
    "false", "in", "module", "nil", "not", "or", "private", "protected",
    "public", "require", "require_relative", "self", "super", "true",
    "undef", "attr_accessor"
};

constexpr std::array<const char*, 14> kRubyControl{
    "break", "case", "do", "else", "elsif", "for", "if", "next",
    "rescue", "return", "then", "unless", "until", "while"
};

constexpr std::array<const char*, 16> kLuaKeywords{
    "and", "end", "false", "function", "global", "in", "local", "nil",
    "not", "or", "self", "true", "require", "print", "pairs", "ipairs"
};

constexpr std::array<const char*, 12> kLuaControl{
    "break", "do", "else", "elseif", "for", "goto", "if", "repeat",
    "return", "then", "until", "while"
};

constexpr std::array<const char*, 18> kPerlKeywords{
    "chomp", "die", "eval", "local", "my", "our", "package", "print",
    "require", "say", "shift", "state", "strict", "sub", "undef", "use",
    "warnings", "qw"
};

constexpr std::array<const char*, 12> kPerlControl{
    "continue", "do", "else", "elsif", "for", "foreach", "if", "last",
    "next", "return", "unless", "while"
};

constexpr std::array<const char*, 42> kSqlKeywords{
    "add", "all", "alter", "and", "as", "asc", "between", "by", "case",
    "check", "column", "constraint", "create", "database", "default",
    "delete", "desc", "distinct", "drop", "else", "end", "exists",
    "from", "full", "group", "having", "in", "index", "inner", "insert",
    "into", "is", "join", "key", "left", "like", "limit", "not", "null",
    "on", "or", "order"
};

constexpr std::array<const char*, 22> kSqlKeywords2{
    "outer", "primary", "references", "right", "select", "set", "table",
    "then", "top", "truncate", "union", "unique", "update", "values",
    "view", "when", "where", "with", "int", "varchar", "text", "boolean"
};

constexpr std::array<const char*, 24> kShellKeywords{
    "function", "export", "local", "readonly", "declare", "typeset",
    "unset", "source", "alias", "true", "false", "set", "shopt",
    "echo", "printf", "cd", "pwd", "exit", "eval", "exec", "sudo",
    "grep", "awk", "sed"
};

constexpr std::array<const char*, 14> kShellControl{
    "if", "then", "elif", "else", "fi", "for", "in", "do", "done",
    "while", "until", "case", "esac", "return"
};

constexpr std::array<const char*, 26> kPowerShellKeywords{
    "begin", "class", "data", "dynamicparam", "end", "enum", "filter",
    "function", "in", "param", "process", "true", "false", "null",
    "using", "workflow", "global", "local", "script", "private",
    "write-host", "write-output", "get-childitem", "set-location",
    "new-item", "remove-item"
};

constexpr std::array<const char*, 16> kPowerShellControl{
    "break", "catch", "continue", "do", "else", "elseif", "exit",
    "finally", "for", "foreach", "if", "return", "switch", "throw",
    "try", "while"
};

constexpr std::array<const char*, 24> kBatchKeywords{
    "echo", "off", "on", "set", "setlocal", "endlocal", "cd", "chdir",
    "cls", "copy", "del", "dir", "erase", "md", "mkdir", "move",
    "path", "pause", "popd", "pushd", "rd", "ren", "rmdir", "title"
};

constexpr std::array<const char*, 12> kBatchControl{
    "call", "else", "equ", "errorlevel", "exist", "exit", "for",
    "goto", "if", "in", "do", "not"
};

constexpr std::array<const char*, 24> kAppleScriptKeywords{
    "activate", "and", "application", "as", "copy", "count", "display",
    "end", "false", "get", "global", "in", "is", "it", "local", "me",
    "not", "of", "on", "or", "property", "set", "tell", "true"
};

constexpr std::array<const char*, 12> kAppleScriptControl{
    "continue", "else", "error", "exit", "if", "repeat", "return",
    "then", "try", "until", "while", "with"
};

constexpr std::array<const char*, 22> kCmakeKeywords{
    "cmake_minimum_required", "project", "set", "unset", "option",
    "add_executable", "add_library", "target_link_libraries",
    "target_include_directories", "target_compile_options",
    "target_compile_definitions", "target_link_options",
    "set_target_properties", "include", "find_package",
    "FetchContent_Declare", "FetchContent_MakeAvailable",
    "list", "message", "function", "macro", "install"
};

constexpr std::array<const char*, 12> kCmakeControl{
    "if", "elseif", "else", "endif", "foreach", "endforeach",
    "while", "endwhile", "endfunction", "endmacro", "return", "break"
};

constexpr std::array<const char*, 12> kCmakeConstants{
    "PRIVATE", "PUBLIC", "INTERFACE", "STATIC", "SHARED", "OBJECT",
    "REQUIRED", "TRUE", "FALSE", "ON", "OFF", "CACHE"
};

constexpr std::array<const char*, 18> kDockerKeywords{
    "from", "run", "cmd", "label", "maintainer", "expose", "env",
    "add", "copy", "entrypoint", "volume", "user", "workdir", "arg",
    "onbuild", "stopsignal", "healthcheck", "shell"
};

constexpr std::array<const char*, 26> kShaderKeywords{
    "attribute", "const", "uniform", "varying", "layout", "in", "out",
    "inout", "cbuffer", "struct", "register", "packoffset", "sampler",
    "technique", "pass", "discard", "flat", "smooth", "centroid",
    "shared", "coherent", "volatile", "restrict", "readonly", "writeonly", "true"
};

constexpr std::array<const char*, 24> kShaderTypes{
    "void", "bool", "int", "uint", "float", "double", "vec2", "vec3",
    "vec4", "ivec2", "ivec3", "ivec4", "mat2", "mat3", "mat4",
    "float2", "float3", "float4", "float4x4", "sampler2D", "Texture2D",
    "SamplerState", "SV_Position", "SV_Target"
};

TokenKind classify_word(LanguageId lang, std::string_view word, bool followed_by_paren) {
    switch (lang) {
        case LanguageId::Cpp:
        case LanguageId::ObjC:
            if (in_array(word, kCppControl)) return TokenKind::Control;
            if (in_array(word, kCppKeywords)) return TokenKind::Keyword;
            if (in_array(word, kCppTypes)) return TokenKind::Type;
            break;
        case LanguageId::C:
            if (in_array(word, kCControl)) return TokenKind::Control;
            if (in_array(word, kCKeywords)) return TokenKind::Keyword;
            if (in_array(word, kCTypes)) return TokenKind::Type;
            break;
        case LanguageId::Asm: {
            std::string lw = lower_ascii(word);
            if (in_array(lw, kAsmControl)) return TokenKind::Control;
            if (in_array(lw, kAsmInstructions)) return TokenKind::Keyword;
            if (in_array(lw, kAsmRegisters)) return TokenKind::Type;
            if (in_array(lw, kAsmDirectives)) return TokenKind::Preproc;
            break;
        }
        case LanguageId::Rust:
            if (in_array(word, kRustControl)) return TokenKind::Control;
            if (in_array(word, kRustKeywords)) return TokenKind::Keyword;
            if (in_array(word, kRustTypes)) return TokenKind::Type;
            break;
        case LanguageId::Zig:
            if (in_array(word, kZigControl)) return TokenKind::Control;
            if (in_array(word, kZigKeywords)) return TokenKind::Keyword;
            if (in_array(word, kZigTypes)) return TokenKind::Type;
            if (word == "null" || word == "undefined") return TokenKind::Number;
            break;
        case LanguageId::Go:
            if (in_array(word, kGoControl)) return TokenKind::Control;
            if (in_array(word, kGoKeywords)) return TokenKind::Keyword;
            if (in_array(word, kGoTypes)) return TokenKind::Type;
            break;
        case LanguageId::Java:
            if (in_array(word, kJavaControl)) return TokenKind::Control;
            if (in_array(word, kJavaKeywords)) return TokenKind::Keyword;
            if (in_array(word, kJavaTypes)) return TokenKind::Type;
            break;
        case LanguageId::CSharp:
            if (in_array(word, kCSharpControl)) return TokenKind::Control;
            if (in_array(word, kCSharpKeywords)) return TokenKind::Keyword;
            if (in_array(word, kCSharpTypes)) return TokenKind::Type;
            break;
        case LanguageId::Swift:
            if (in_array(word, kSwiftControl)) return TokenKind::Control;
            if (in_array(word, kSwiftKeywords)) return TokenKind::Keyword;
            if (in_array(word, kSwiftTypes)) return TokenKind::Type;
            break;
        case LanguageId::Kotlin:
            if (in_array(word, kKotlinControl)) return TokenKind::Control;
            if (in_array(word, kKotlinKeywords)) return TokenKind::Keyword;
            if (in_array(word, kKotlinTypes)) return TokenKind::Type;
            break;
        case LanguageId::Python:
            if (in_array(word, kPythonControl)) return TokenKind::Control;
            if (in_array(word, kPythonKeywords)) return TokenKind::Keyword;
            if (in_array(word, kPythonTypes)) return TokenKind::Type;
            break;
        case LanguageId::JavaScript:
        case LanguageId::TypeScript:
            if (in_array(word, kJsControl)) return TokenKind::Control;
            if (in_array(word, kJsKeywords)) return TokenKind::Keyword;
            if (in_array(word, kJsTypes)) return TokenKind::Type;
            break;
        case LanguageId::Php:
            if (in_array(word, kPhpControl)) return TokenKind::Control;
            if (in_array(word, kPhpKeywords)) return TokenKind::Keyword;
            break;
        case LanguageId::Ruby:
            if (in_array(word, kRubyControl)) return TokenKind::Control;
            if (in_array(word, kRubyKeywords)) return TokenKind::Keyword;
            break;
        case LanguageId::Lua:
            if (in_array(word, kLuaControl)) return TokenKind::Control;
            if (in_array(word, kLuaKeywords)) return TokenKind::Keyword;
            break;
        case LanguageId::Perl:
            if (in_array(word, kPerlControl)) return TokenKind::Control;
            if (in_array(word, kPerlKeywords)) return TokenKind::Keyword;
            break;
        case LanguageId::Sql: {
            std::string lw = lower_ascii(word);
            if (in_array(lw, kSqlKeywords) || in_array(lw, kSqlKeywords2)) return TokenKind::Keyword;
            break;
        }
        case LanguageId::Shell:
            if (in_array(word, kShellControl)) return TokenKind::Control;
            if (in_array(word, kShellKeywords)) return TokenKind::Keyword;
            break;
        case LanguageId::PowerShell: {
            std::string lw = lower_ascii(word);
            if (in_array(lw, kPowerShellControl)) return TokenKind::Control;
            if (in_array(lw, kPowerShellKeywords)) return TokenKind::Keyword;
            if (lw.find('-') != std::string::npos) return TokenKind::Function;
            break;
        }
        case LanguageId::Batch: {
            std::string lw = lower_ascii(word);
            if (lw == "rem") return TokenKind::Comment;
            if (in_array(lw, kBatchControl)) return TokenKind::Control;
            if (in_array(lw, kBatchKeywords)) return TokenKind::Keyword;
            break;
        }
        case LanguageId::AppleScript: {
            std::string lw = lower_ascii(word);
            if (in_array(lw, kAppleScriptControl)) return TokenKind::Control;
            if (in_array(lw, kAppleScriptKeywords)) return TokenKind::Keyword;
            break;
        }
        case LanguageId::CMake:
            if (in_array(word, kCmakeControl)) return TokenKind::Control;
            if (in_array(word, kCmakeKeywords)) return TokenKind::Keyword;
            if (in_array(word, kCmakeConstants)) return TokenKind::Type;
            break;
        case LanguageId::Dockerfile: {
            std::string lw = lower_ascii(word);
            if (in_array(lw, kDockerKeywords)) return TokenKind::Keyword;
            break;
        }
        case LanguageId::Json:
        case LanguageId::Yaml:
        case LanguageId::Toml:
            if (word == "true" || word == "false" || word == "null") return TokenKind::Control;
            break;
        case LanguageId::Glsl:
        case LanguageId::Hlsl:
            if (in_array(word, kCppControl)) return TokenKind::Control;
            if (in_array(word, kShaderKeywords)) return TokenKind::Keyword;
            if (in_array(word, kShaderTypes)) return TokenKind::Type;
            break;
        default:
            break;
    }

    if (followed_by_paren && lang != LanguageId::Plain && lang != LanguageId::Markdown) {
        return TokenKind::Function;
    }
    if (!word.empty() && word.front() >= 'A' && word.front() <= 'Z' &&
        (lang == LanguageId::Cpp || lang == LanguageId::Rust || lang == LanguageId::Zig ||
         lang == LanguageId::Python || lang == LanguageId::Go || lang == LanguageId::Java ||
         lang == LanguageId::CSharp || lang == LanguageId::Swift || lang == LanguageId::Kotlin ||
         lang == LanguageId::TypeScript)) {
        bool all_upper = std::all_of(word.begin(), word.end(), [](char ch) {
            return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
        });
        if (!all_upper) {
            return TokenKind::Type;
        }
    }
    return TokenKind::Plain;
}

bool supports_c_block_comment(LanguageId lang) {
    return lang == LanguageId::Cpp || lang == LanguageId::C || lang == LanguageId::Rust ||
           lang == LanguageId::Go || lang == LanguageId::Java || lang == LanguageId::CSharp ||
           lang == LanguageId::Swift || lang == LanguageId::Kotlin || lang == LanguageId::ObjC ||
           lang == LanguageId::JavaScript || lang == LanguageId::TypeScript ||
           lang == LanguageId::Php || lang == LanguageId::Css || lang == LanguageId::Sql ||
           lang == LanguageId::Json || lang == LanguageId::Glsl || lang == LanguageId::Hlsl;
}

bool supports_slash_line_comment(LanguageId lang) {
    return lang == LanguageId::Cpp || lang == LanguageId::C || lang == LanguageId::Rust ||
           lang == LanguageId::Zig || lang == LanguageId::Go || lang == LanguageId::Java ||
           lang == LanguageId::CSharp || lang == LanguageId::Swift || lang == LanguageId::Kotlin ||
           lang == LanguageId::ObjC || lang == LanguageId::JavaScript ||
           lang == LanguageId::TypeScript || lang == LanguageId::Php ||
           lang == LanguageId::Json || lang == LanguageId::Asm ||
           lang == LanguageId::Glsl || lang == LanguageId::Hlsl;
}

bool supports_hash_line_comment(LanguageId lang) {
    return lang == LanguageId::Python || lang == LanguageId::Shell ||
           lang == LanguageId::PowerShell || lang == LanguageId::CMake ||
           lang == LanguageId::Makefile || lang == LanguageId::Dockerfile ||
           lang == LanguageId::Yaml || lang == LanguageId::Toml ||
           lang == LanguageId::Ini || lang == LanguageId::Ruby ||
           lang == LanguageId::Perl || lang == LanguageId::Php || lang == LanguageId::Asm;
}

bool supports_dash_line_comment(LanguageId lang) {
    return lang == LanguageId::Lua || lang == LanguageId::Sql || lang == LanguageId::AppleScript;
}

uint8_t tokenize_markdown(std::string_view line, uint8_t state, std::vector<TokenSpan>& out) {
    if (line.starts_with("```")) {
        push_span(out, 0, line.size(), TokenKind::Preproc);
        return state == 1 ? 0 : 1;
    }
    if (state == 1) {
        push_span(out, 0, line.size(), TokenKind::String);
        return 1;
    }
    size_t i = 0;
    while (i < line.size() && line[i] == ' ') ++i;
    if (i < line.size() && line[i] == '#') {
        push_span(out, 0, line.size(), TokenKind::Keyword);
        return 0;
    }
    if (i < line.size() && line[i] == '>') {
        push_span(out, 0, line.size(), TokenKind::Comment);
        return 0;
    }
    size_t pos = 0;
    while (pos < line.size()) {
        if (line[pos] == '`') {
            size_t end = line.find('`', pos + 1);
            if (end != std::string_view::npos) {
                push_span(out, pos, end - pos + 1, TokenKind::String);
                pos = end + 1;
                continue;
            }
        }
        if (line[pos] == '[' || line[pos] == ']' || line[pos] == '(' || line[pos] == ')' ||
            line[pos] == '*' || line[pos] == '-') {
            push_span(out, pos, 1, TokenKind::Operator);
            ++pos;
            continue;
        }
        size_t next = pos + 1;
        while (next < line.size() && line[next] != '`' && line[next] != '[' &&
               line[next] != ']' && line[next] != '(' && line[next] != ')' &&
               line[next] != '*') {
            ++next;
        }
        push_span(out, pos, next - pos, TokenKind::Plain);
        pos = next;
    }
    return 0;
}

uint8_t tokenize_markup(std::string_view line, uint8_t state, std::vector<TokenSpan>& out) {
    size_t i = 0;
    size_t n = line.size();
    if (state == 1) {
        size_t close = line.find("-->");
        if (close == std::string_view::npos) {
            push_span(out, 0, n, TokenKind::Comment);
            return 1;
        }
        push_span(out, 0, close + 3, TokenKind::Comment);
        i = close + 3;
    }
    while (i < n) {
        if (line.substr(i).starts_with("<!--")) {
            size_t close = line.find("-->", i + 4);
            if (close == std::string_view::npos) {
                push_span(out, i, n - i, TokenKind::Comment);
                return 1;
            }
            push_span(out, i, close + 3 - i, TokenKind::Comment);
            i = close + 3;
            continue;
        }
        if (line[i] == '<') {
            size_t j = i + 1;
            if (j < n && (line[j] == '/' || line[j] == '?' || line[j] == '!')) ++j;
            size_t t0 = j;
            while (j < n && (is_ident_char(line[j]) || line[j] == '-' || line[j] == ':')) ++j;
            push_span(out, i, t0 - i, TokenKind::Operator);
            push_span(out, t0, j - t0, TokenKind::Keyword);
            i = j;
            continue;
        }
        if (line[i] == '>' || line[i] == '/' || line[i] == '=') {
            push_span(out, i, 1, TokenKind::Operator);
            ++i;
            continue;
        }
        if (line[i] == '"' || line[i] == '\'') {
            char q = line[i];
            size_t j = i + 1;
            while (j < n && line[j] != q) ++j;
            if (j < n) ++j;
            push_span(out, i, j - i, TokenKind::String);
            i = j;
            continue;
        }
        if (is_ident_start(line[i])) {
            size_t j = i + 1;
            while (j < n && (is_ident_char(line[j]) || line[j] == '-')) ++j;
            size_t k = j;
            while (k < n && line[k] == ' ') ++k;
            push_span(out, i, j - i, (k < n && line[k] == '=') ? TokenKind::Type : TokenKind::Plain);
            i = j;
            continue;
        }
        push_span(out, i, 1, TokenKind::Plain);
        ++i;
    }
    return 0;
}

}

LanguageId detect_language(const std::filesystem::path& file_path) {
    if (file_path.empty()) {
        return LanguageId::Plain;
    }
    std::string fname = lower_ascii(file_path.filename().string());
    if (fname == "cmakelists.txt" || fname.ends_with(".cmake")) return LanguageId::CMake;
    if (fname == "makefile" || fname == "gnumakefile" || fname.ends_with(".mk")) return LanguageId::Makefile;
    if (fname == "dockerfile" || fname.starts_with("dockerfile.")) return LanguageId::Dockerfile;
    if (fname == ".bashrc" || fname == ".zshrc" || fname == ".profile" || fname == ".bash_profile") return LanguageId::Shell;

    std::string ext = lower_ascii(file_path.extension().string());
    if (ext == ".cpp" || ext == ".cc" || ext == ".cxx" || ext == ".hpp" ||
        ext == ".hh" || ext == ".hxx" || ext == ".ipp" || ext == ".tpp" || ext == ".inl") return LanguageId::Cpp;
    if (ext == ".c" || ext == ".h") return LanguageId::C;
    if (ext == ".asm" || ext == ".s" || ext == ".nasm" || ext == ".inc") return LanguageId::Asm;
    if (ext == ".rs") return LanguageId::Rust;
    if (ext == ".zig" || ext == ".zon") return LanguageId::Zig;
    if (ext == ".go") return LanguageId::Go;
    if (ext == ".java") return LanguageId::Java;
    if (ext == ".cs") return LanguageId::CSharp;
    if (ext == ".swift") return LanguageId::Swift;
    if (ext == ".kt" || ext == ".kts") return LanguageId::Kotlin;
    if (ext == ".m" || ext == ".mm") return LanguageId::ObjC;
    if (ext == ".py" || ext == ".pyi" || ext == ".pyw") return LanguageId::Python;
    if (ext == ".js" || ext == ".mjs" || ext == ".cjs" || ext == ".jsx") return LanguageId::JavaScript;
    if (ext == ".ts" || ext == ".tsx" || ext == ".mts" || ext == ".cts") return LanguageId::TypeScript;
    if (ext == ".php" || ext == ".phtml") return LanguageId::Php;
    if (ext == ".rb" || ext == ".rake" || ext == ".gemspec") return LanguageId::Ruby;
    if (ext == ".lua") return LanguageId::Lua;
    if (ext == ".pl" || ext == ".pm") return LanguageId::Perl;
    if (ext == ".html" || ext == ".htm" || ext == ".xhtml") return LanguageId::Html;
    if (ext == ".css" || ext == ".scss" || ext == ".less") return LanguageId::Css;
    if (ext == ".sql") return LanguageId::Sql;
    if (ext == ".sh" || ext == ".bash" || ext == ".zsh" || ext == ".fish" || ext == ".ksh" || ext == ".command") return LanguageId::Shell;
    if (ext == ".ps1" || ext == ".psm1" || ext == ".psd1") return LanguageId::PowerShell;
    if (ext == ".bat" || ext == ".cmd") return LanguageId::Batch;
    if (ext == ".applescript" || ext == ".scpt") return LanguageId::AppleScript;
    if (ext == ".json" || ext == ".jsonc") return LanguageId::Json;
    if (ext == ".yml" || ext == ".yaml") return LanguageId::Yaml;
    if (ext == ".toml") return LanguageId::Toml;
    if (ext == ".xml" || ext == ".plist" || ext == ".svg" || ext == ".xaml" || ext == ".csproj") return LanguageId::Xml;
    if (ext == ".ini" || ext == ".cfg" || ext == ".conf" || ext == ".env") return LanguageId::Ini;
    if (ext == ".glsl" || ext == ".vert" || ext == ".frag" || ext == ".comp" || ext == ".geom") return LanguageId::Glsl;
    if (ext == ".hlsl" || ext == ".fx" || ext == ".hlsli") return LanguageId::Hlsl;
    if (ext == ".md" || ext == ".markdown") return LanguageId::Markdown;
    return LanguageId::Plain;
}

Color token_color(const SyntaxColors& palette, TokenKind kind) {
    switch (kind) {
        case TokenKind::Plain: return palette.plain;
        case TokenKind::Keyword: return palette.keyword;
        case TokenKind::Control: return palette.control;
        case TokenKind::Type: return palette.type;
        case TokenKind::Function: return palette.function;
        case TokenKind::String: return palette.string;
        case TokenKind::Number: return palette.number;
        case TokenKind::Comment: return palette.comment;
        case TokenKind::Preproc: return palette.preproc;
        case TokenKind::Operator: return palette.op;
        default: return palette.plain;
    }
}

uint8_t tokenize_line(LanguageId lang, std::string_view line, uint8_t start_state, std::vector<TokenSpan>& out) {
    out.clear();
    if (line.empty()) return start_state;
    if (lang == LanguageId::Plain) {
        push_span(out, 0, line.size(), TokenKind::Plain);
        return 0;
    }
    if (lang == LanguageId::Markdown) return tokenize_markdown(line, start_state, out);
    if (lang == LanguageId::Html || lang == LanguageId::Xml) return tokenize_markup(line, start_state, out);

    size_t i = 0;
    size_t n = line.size();
    uint8_t state = start_state;

    if (state == 1 && supports_c_block_comment(lang)) {
        size_t close = line.find("*/");
        if (close == std::string_view::npos) {
            push_span(out, 0, n, TokenKind::Comment);
            return 1;
        }
        push_span(out, 0, close + 2, TokenKind::Comment);
        i = close + 2;
        state = 0;
    } else if ((state == 2 || state == 3) && lang == LanguageId::Python) {
        std::string_view delim = (state == 2) ? "\"\"\"" : "'''";
        size_t close = line.find(delim);
        if (close == std::string_view::npos) {
            push_span(out, 0, n, TokenKind::String);
            return state;
        }
        push_span(out, 0, close + 3, TokenKind::String);
        i = close + 3;
        state = 0;
    }

    while (i < n) {
        char c = line[i];

        if (c == ' ' || c == '\t') {
            size_t j = i + 1;
            while (j < n && (line[j] == ' ' || line[j] == '\t')) ++j;
            push_span(out, i, j - i, TokenKind::Plain);
            i = j;
            continue;
        }

        if (supports_c_block_comment(lang) && c == '/' && i + 1 < n && line[i + 1] == '*') {
            size_t close = line.find("*/", i + 2);
            if (close == std::string_view::npos) {
                push_span(out, i, n - i, TokenKind::Comment);
                return 1;
            }
            push_span(out, i, close + 2 - i, TokenKind::Comment);
            i = close + 2;
            continue;
        }

        if (supports_slash_line_comment(lang) && c == '/' && i + 1 < n && line[i + 1] == '/') {
            push_span(out, i, n - i, TokenKind::Comment);
            return 0;
        }

        if (supports_dash_line_comment(lang) && c == '-' && i + 1 < n && line[i + 1] == '-') {
            push_span(out, i, n - i, TokenKind::Comment);
            return 0;
        }

        if ((lang == LanguageId::Asm || lang == LanguageId::Ini) && c == ';') {
            push_span(out, i, n - i, TokenKind::Comment);
            return 0;
        }

        if (lang == LanguageId::Batch && c == ':' && i + 1 < n && line[i + 1] == ':') {
            push_span(out, i, n - i, TokenKind::Comment);
            return 0;
        }

        if (supports_hash_line_comment(lang) && c == '#') {
            push_span(out, i, n - i, TokenKind::Comment);
            return 0;
        }

        if ((lang == LanguageId::Toml || lang == LanguageId::Ini) && c == '[') {
            size_t close = line.find(']', i + 1);
            if (close != std::string_view::npos) {
                push_span(out, i, close + 1 - i, TokenKind::Keyword);
                i = close + 1;
                continue;
            }
        }

        if ((lang == LanguageId::Cpp || lang == LanguageId::C || lang == LanguageId::ObjC ||
             lang == LanguageId::CSharp || lang == LanguageId::Glsl || lang == LanguageId::Hlsl) && c == '#') {
            size_t j = i + 1;
            while (j < n && (is_ident_char(line[j]) || line[j] == ' ' || line[j] == '\t')) {
                if (is_ident_char(line[j])) {
                    while (j < n && is_ident_char(line[j])) ++j;
                    break;
                }
                ++j;
            }
            push_span(out, i, j - i, TokenKind::Preproc);
            i = j;
            continue;
        }

        if (lang == LanguageId::Rust && c == '#' && i + 1 < n && (line[i + 1] == '[' || line[i + 1] == '!')) {
            push_span(out, i, n - i, TokenKind::Preproc);
            return 0;
        }

        if ((lang == LanguageId::Zig || lang == LanguageId::Python || lang == LanguageId::Java ||
             lang == LanguageId::Kotlin || lang == LanguageId::ObjC || lang == LanguageId::Swift) &&
            c == '@' && i + 1 < n && is_ident_start(line[i + 1])) {
            size_t j = i + 2;
            while (j < n && is_ident_char(line[j])) ++j;
            push_span(out, i, j - i, TokenKind::Preproc);
            i = j;
            continue;
        }

        if (lang == LanguageId::Asm && c == '.' && i + 1 < n && is_ident_start(line[i + 1])) {
            size_t j = i + 2;
            while (j < n && is_ident_char(line[j])) ++j;
            push_span(out, i, j - i, TokenKind::Preproc);
            i = j;
            continue;
        }

        if ((lang == LanguageId::PowerShell || lang == LanguageId::Shell ||
             lang == LanguageId::Php || lang == LanguageId::Perl) &&
            c == '$' && i + 1 < n && (is_ident_start(line[i + 1]) || line[i + 1] == '{')) {
            size_t j = i + 1;
            if (line[j] == '{') {
                size_t close = line.find('}', j + 1);
                j = (close != std::string_view::npos) ? (close + 1) : n;
            } else {
                while (j < n && (is_ident_char(line[j]) || line[j] == ':')) ++j;
            }
            push_span(out, i, j - i, TokenKind::Type);
            i = j;
            continue;
        }

        if (lang == LanguageId::Batch && c == '%' && i + 1 < n) {
            size_t close = line.find('%', i + 1);
            if (close != std::string_view::npos && close > i + 1) {
                push_span(out, i, close + 1 - i, TokenKind::Type);
                i = close + 1;
                continue;
            }
        }

        if (lang == LanguageId::Python &&
            ((c == '"' && i + 2 < n && line[i + 1] == '"' && line[i + 2] == '"') ||
             (c == '\'' && i + 2 < n && line[i + 1] == '\'' && line[i + 2] == '\''))) {
            std::string_view delim = (c == '"') ? "\"\"\"" : "'''";
            size_t close = line.find(delim, i + 3);
            if (close == std::string_view::npos) {
                push_span(out, i, n - i, TokenKind::String);
                return (c == '"') ? 2 : 3;
            }
            push_span(out, i, close + 3 - i, TokenKind::String);
            i = close + 3;
            continue;
        }

        if (c == '"' || (c == '\'' && lang != LanguageId::Rust) ||
            (c == '`' && (lang == LanguageId::JavaScript || lang == LanguageId::TypeScript ||
                          lang == LanguageId::Go || lang == LanguageId::Shell))) {
            char quote = c;
            size_t j = i + 1;
            while (j < n) {
                if (line[j] == '\\' && j + 1 < n) {
                    j += 2;
                    continue;
                }
                if (line[j] == quote) {
                    ++j;
                    break;
                }
                ++j;
            }
            TokenKind sk = TokenKind::String;
            if (lang == LanguageId::Json && quote == '"') {
                size_t k = j;
                while (k < n && (line[k] == ' ' || line[k] == '\t')) ++k;
                if (k < n && line[k] == ':') sk = TokenKind::Keyword;
            }
            push_span(out, i, j - i, sk);
            i = j;
            continue;
        }

        if (lang == LanguageId::Rust && c == '\'') {
            if (i + 2 < n && line[i + 2] == '\'') {
                push_span(out, i, 3, TokenKind::String);
                i += 3;
                continue;
            }
            if (i + 1 < n && line[i + 1] == '\\' && i + 3 < n && line[i + 3] == '\'') {
                push_span(out, i, 4, TokenKind::String);
                i += 4;
                continue;
            }
            if (i + 1 < n && is_ident_start(line[i + 1])) {
                size_t j = i + 2;
                while (j < n && is_ident_char(line[j])) ++j;
                push_span(out, i, j - i, TokenKind::Preproc);
                i = j;
                continue;
            }
        }

        if ((lang == LanguageId::Cpp || lang == LanguageId::C || lang == LanguageId::ObjC) &&
            c == '<' && !out.empty()) {
            bool is_include = false;
            for (const auto& sp : out) {
                if (sp.kind == TokenKind::Preproc &&
                    line.substr(sp.start, sp.length).find("include") != std::string_view::npos) {
                    is_include = true;
                    break;
                }
            }
            if (is_include) {
                size_t close = line.find('>', i + 1);
                if (close != std::string_view::npos) {
                    push_span(out, i, close + 1 - i, TokenKind::String);
                    i = close + 1;
                    continue;
                }
            }
        }

        if (is_digit(c) || (lang == LanguageId::Asm && c == '$' && i + 1 < n && is_digit(line[i + 1]))) {
            size_t j = i + 1;
            while (j < n && (is_hex_digit(line[j]) || line[j] == 'x' || line[j] == 'X' ||
                             line[j] == 'b' || line[j] == 'B' || line[j] == 'o' ||
                             line[j] == 'O' || line[j] == '.' || line[j] == '_' ||
                             line[j] == '\'' || line[j] == 'u' || line[j] == 'U' ||
                             line[j] == 'l' || line[j] == 'L' || line[j] == 'f' ||
                             line[j] == 'F' || line[j] == 'h' || line[j] == 'H')) {
                ++j;
            }
            push_span(out, i, j - i, TokenKind::Number);
            i = j;
            continue;
        }

        if (is_ident_start(c)) {
            size_t j = i + 1;
            while (j < n && (is_ident_char(line[j]) ||
                             ((lang == LanguageId::PowerShell || lang == LanguageId::Css) && line[j] == '-'))) {
                ++j;
            }
            std::string_view word = line.substr(i, j - i);
            if (lang == LanguageId::Batch && lower_ascii(word) == "rem" && (j == n || line[j] == ' ' || line[j] == '\t')) {
                push_span(out, i, n - i, TokenKind::Comment);
                return 0;
            }
            if (lang == LanguageId::Rust && j < n && line[j] == '!') {
                push_span(out, i, (j + 1) - i, TokenKind::Function);
                i = j + 1;
                continue;
            }
            size_t k = j;
            while (k < n && (line[k] == ' ' || line[k] == '\t')) ++k;
            if ((lang == LanguageId::Yaml || lang == LanguageId::Ini || lang == LanguageId::Toml ||
                 lang == LanguageId::Css) && k < n && (line[k] == ':' || line[k] == '=')) {
                push_span(out, i, j - i, TokenKind::Keyword);
                i = j;
                continue;
            }
            bool has_paren = (k < n && line[k] == '(');
            TokenKind kind = classify_word(lang, word, has_paren);
            push_span(out, i, j - i, kind);
            i = j;
            continue;
        }

        if (lang == LanguageId::CMake && c == '$' && i + 1 < n && line[i + 1] == '{') {
            size_t close = line.find('}', i + 2);
            if (close != std::string_view::npos) {
                push_span(out, i, close + 1 - i, TokenKind::Type);
                i = close + 1;
                continue;
            }
        }

        push_span(out, i, 1, TokenKind::Operator);
        ++i;
    }

    return 0;
}

void SyntaxCache::sync(const Document& doc, size_t max_line_needed) {
    if (cached_doc_id_ != doc.id() || cached_version_ != doc.version() || cached_lang_ != doc.language()) {
        lines_.clear();
        cached_doc_id_ = doc.id();
        cached_version_ = doc.version();
        cached_lang_ = doc.language();
    }

    size_t total = doc.buffer().line_count();
    size_t target = std::min(total, max_line_needed + 1);
    if (lines_.size() >= target) {
        return;
    }

    size_t start_idx = lines_.size();
    lines_.resize(target);
    uint8_t state = (start_idx > 0) ? lines_[start_idx - 1].exit_state : 0;

    for (size_t idx = start_idx; idx < target; ++idx) {
        lines_[idx].entry_state = state;
        std::string text = doc.buffer().line_text(idx);
        state = tokenize_line(cached_lang_, text, state, lines_[idx].spans);
        lines_[idx].exit_state = state;
    }
}

const std::vector<TokenSpan>& SyntaxCache::line_tokens(size_t line_idx) const {
    if (line_idx >= lines_.size()) {
        return empty_;
    }
    return lines_[line_idx].spans;
}

}
