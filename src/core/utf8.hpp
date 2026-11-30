#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace alya::utf8 {

inline size_t char_byte_len(uint8_t lead) {
    if ((lead & 0x80) == 0) {
        return 1;
    }
    if ((lead & 0xE0) == 0xC0) {
        return 2;
    }
    if ((lead & 0xF0) == 0xE0) {
        return 3;
    }
    if ((lead & 0xF8) == 0xF0) {
        return 4;
    }
    return 1;
}

inline size_t next_char(std::string_view s, size_t offset) {
    if (offset >= s.size()) {
        return s.size();
    }
    size_t step = char_byte_len(static_cast<uint8_t>(s[offset]));
    size_t next = offset + step;
    while (next < s.size() && (static_cast<uint8_t>(s[next]) & 0xC0) == 0x80) {
        ++next;
    }
    return next > s.size() ? s.size() : next;
}

inline size_t prev_char(std::string_view s, size_t offset) {
    if (offset == 0) {
        return 0;
    }
    size_t prev = offset > s.size() ? s.size() : offset;
    --prev;
    while (prev > 0 && (static_cast<uint8_t>(s[prev]) & 0xC0) == 0x80) {
        --prev;
    }
    return prev;
}

inline size_t count_codepoints(std::string_view s) {
    size_t count = 0;
    size_t i = 0;
    while (i < s.size()) {
        i = next_char(s, i);
        ++count;
    }
    return count;
}

inline std::string encode_codepoint(uint32_t cp) {
    std::string out;
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    return out;
}

}
