#pragma once

#include "core/types.hpp"

#include <cmath>

namespace alya {

struct SmoothFloat {
    float current = 0.0f;
    float target = 0.0f;
    float speed = 16.0f;

    void snap(float v) {
        current = v;
        target = v;
    }

    bool step(float dt) {
        float diff = target - current;
        if (std::abs(diff) < 0.001f) {
            current = target;
            return false;
        }
        float alpha = 1.0f - std::exp(-speed * dt);
        current += diff * alpha;
        return std::abs(target - current) >= 0.001f;
    }

    bool active() const {
        return std::abs(target - current) >= 0.001f;
    }
};

struct SmoothColor {
    Color current{};
    Color target{};
    float progress = 1.0f;
    float speed = 14.0f;

    void snap(Color c) {
        current = c;
        target = c;
        progress = 1.0f;
    }

    bool step(float dt, Color next_target) {
        if (next_target.r != target.r || next_target.g != target.g ||
            next_target.b != target.b || next_target.a != target.a) {
            target = next_target;
            progress = 0.0f;
        }
        if (progress >= 1.0f) {
            current = target;
            return false;
        }
        float alpha = 1.0f - std::exp(-speed * dt);
        current = Color::lerp(current, target, alpha);
        progress += alpha;
        if (progress >= 0.995f || (current.r == target.r && current.g == target.g &&
                                   current.b == target.b && current.a == target.a)) {
            current = target;
            progress = 1.0f;
            return false;
        }
        return true;
    }
};

}
