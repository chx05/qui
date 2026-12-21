#pragma once

#include "../core/component.hpp"
#include "../core/context.hpp"

namespace qui {

    struct Spacer : Component {
        float width = 0.0f;
        float height = 0.0f;
        bool flex_x = false;
        bool flex_y = false;

        Spacer() = default;
        Spacer(float width, float height, bool flex_x = false, bool flex_y = false)
            : width(width), height(height), flex_x(flex_x), flex_y(flex_y) {
        }

        static Spacer flex() { return Spacer(0.0f, 0.0f, true, true); }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            return { width * s, height * s };
        }

        void render(Rectangle /*bounds*/) override {}
        bool expands_x() const override { return flex_x; }
        bool expands_y() const override { return flex_y; }
    };

} // namespace qui
