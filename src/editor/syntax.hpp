#pragma once

#include "theme/theme.hpp"

#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace alya {

class Document;

enum class TokenKind : uint8_t {
    Plain = 0,
    Keyword,
    Control,
    Type,
    Function,
    String,
    Number,
    Comment,
    Preproc,
    Operator
};

struct TokenSpan {
    uint32_t start = 0;
    uint32_t length = 0;
    TokenKind kind = TokenKind::Plain;
};

struct CachedLineTokens {
    uint8_t entry_state = 0;
    uint8_t exit_state = 0;
    std::vector<TokenSpan> spans;
};

LanguageId detect_language(const std::filesystem::path& file_path);
Color token_color(const SyntaxColors& palette, TokenKind kind);
uint8_t tokenize_line(LanguageId lang, std::string_view line, uint8_t start_state, std::vector<TokenSpan>& out);

class SyntaxCache {
public:
    void sync(const Document& doc, size_t max_line_needed);
    const std::vector<TokenSpan>& line_tokens(size_t line_idx) const;

private:
    uint64_t cached_doc_id_ = 0;
    uint64_t cached_version_ = 0;
    LanguageId cached_lang_ = LanguageId::Plain;
    std::vector<CachedLineTokens> lines_;
    std::vector<TokenSpan> empty_;
};

}
