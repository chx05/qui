#pragma once

#include "../backend/dpi.hpp"
#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/types.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace qui {

    struct CircleButton : Component {
        Rgba color = { 200, 200, 200, 100 };
        float radius = 12.0f;
        callback_t on_click;

        CircleButton() = default;
        CircleButton(Rgba color, float radius = 12.0f, callback_t on_click = {})
            : color(color), radius(radius), on_click(std::move(on_click)) {
        }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            // Reserve room for the outer ring (1px) plus rounding/AA margin (1px).
            const float d = (radius * g_ctx.dpi_scale + 2.0f) * 2.0f;
            return { d, d };
        }

        void render(Rectangle bounds) override {
            const float r = radius * g_ctx.dpi_scale;
            // Give the horizontal and vertical edges identical pixel coverage.
            const float fb = detail::get_fb_scale();
            const Vector2 center = {
                std::round((bounds.x + bounds.width * 0.5f) * fb) / fb,
                std::round((bounds.y + bounds.height * 0.5f) * fb) / fb
            };
            const float half = std::min(bounds.width, bounds.height) * 0.5f;
            const float outer = std::min(r + 1.0f, std::max(0.0f, half - 0.25f / fb));
            const float inner_r = std::max(0.0f, outer - 1.0f);

            const Vector2 mouse = GetMousePosition();
            const float dx = mouse.x - center.x;
            const float dy = mouse.y - center.y;
            const bool hit_test = detail::is_point_in_scissor(mouse) &&
                (dx * dx + dy * dy <= (outer + 1.0f) * (outer + 1.0f));

            bool hovered = false;
            bool held = false;
            const bool clicked = item_behavior(id, hit_test, &hovered, &held);

            Rgba draw_col = color;
            draw_col.a = (hovered || held) ? 180 : 100;

            detail::draw_sdf_rect({ center.x - outer, center.y - outer, outer * 2.0f, outer * 2.0f },
                outer, BLANK, 2.0f, apply_content_alpha(Color{ 200, 200, 200, 60 }));
            detail::draw_sdf_rect({ center.x - inner_r, center.y - inner_r, inner_r * 2.0f, inner_r * 2.0f },
                inner_r, apply_content_alpha(draw_col.to_color()),
                1.5f, apply_content_alpha(Color{ 255, 255, 255, 40 }));

            if (clicked && on_click) on_click();
        }
    };

} // namespace qui