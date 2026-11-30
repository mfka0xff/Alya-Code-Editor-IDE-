#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace alya {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool contains(float px, float py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

struct Color {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;

    constexpr uint32_t to_u32() const {
        return (static_cast<uint32_t>(a) << 24) |
               (static_cast<uint32_t>(b) << 16) |
               (static_cast<uint32_t>(g) << 8) |
               static_cast<uint32_t>(r);
    }

    constexpr Color with_alpha(uint8_t alpha) const {
        return Color{r, g, b, alpha};
    }

    constexpr Color with_alpha_f(float alpha) const {
        float clamped = std::clamp(alpha, 0.0f, 1.0f);
        return Color{r, g, b, static_cast<uint8_t>(static_cast<float>(a) * clamped)};
    }

    static constexpr Color rgb(uint8_t cr, uint8_t cg, uint8_t cb, uint8_t ca = 255) {
        return Color{cr, cg, cb, ca};
    }

    static Color lerp(Color c1, Color c2, float t) {
        float k = std::clamp(t, 0.0f, 1.0f);
        auto mix = [k](uint8_t u, uint8_t v) -> uint8_t {
            return static_cast<uint8_t>(static_cast<float>(u) + (static_cast<float>(v) - static_cast<float>(u)) * k);
        };
        return Color{mix(c1.r, c2.r), mix(c1.g, c2.g), mix(c1.b, c2.b), mix(c1.a, c2.a)};
    }

    std::string to_hex() const;
    static bool from_hex(std::string_view hex, Color& out);
};

}
