#pragma once

#include "../backend/raylib_api.hpp"

#include <algorithm>
#include <cstdint>

namespace qui {

    struct Rgba {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t a = 255;

        constexpr Rgba(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0, uint8_t a = 255)
            : r(r), g(g), b(b), a(a) {
        }

        static Rgba from_float(float r, float g, float b, float a = 1.0f) {
            auto clamp_byte = [](float v) -> uint8_t {
                return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
                };
            return Rgba(clamp_byte(r), clamp_byte(g), clamp_byte(b), clamp_byte(a));
        }

        Color to_color() const { return Color{ r, g, b, a }; }

        static Rgba lerp(Rgba a, Rgba b, float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            return Rgba(
                static_cast<uint8_t>(a.r + (b.r - a.r) * t + 0.5f),
                static_cast<uint8_t>(a.g + (b.g - a.g) * t + 0.5f),
                static_cast<uint8_t>(a.b + (b.b - a.b) * t + 0.5f),
                static_cast<uint8_t>(a.a + (b.a - a.a) * t + 0.5f)
            );
        }

        Rgba with_alpha(float alpha_mul) const {
            return Rgba(r, g, b, static_cast<uint8_t>(std::clamp(static_cast<float>(a) * alpha_mul, 0.0f, 255.0f)));
        }
    };

    inline float lerp_f(float a, float b, float t) {
        return a + (b - a) * std::clamp(t, 0.0f, 1.0f);
    }

} // namespace qui
