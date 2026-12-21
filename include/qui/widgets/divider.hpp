#pragma once

#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace qui {

    struct DividerOptions {
        float thickness = 1.0f;
        float alpha = 0.55f;
        std::optional<Rgba> color;
    };

    struct Divider : Component {
        DividerOptions options;

        explicit Divider(DividerOptions opts = {})
            : options(std::move(opts)) {
        }

        bool expands_x() const override { return true; }

        LayoutSize measure(float available_w, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            return { std::max(0.0f, available_w), std::max(1.0f, options.thickness * s) };
        }

        void render(Rectangle bounds) override {
            if (bounds.width <= 0.5f) return;
            const float s = g_ctx.dpi_scale;
            const float h = std::max(1.0f, options.thickness * s);
            const Rgba base = options.color ? *options.color : g_style.color(ColorSlot::Border);
            detail::draw_sdf_rect(
                { bounds.x, bounds.y + (bounds.height - h) * 0.5f, bounds.width, h },
                h * 0.5f,
                apply_content_alpha(base.with_alpha(options.alpha).to_color())
            );
        }
    };

} // namespace qui
