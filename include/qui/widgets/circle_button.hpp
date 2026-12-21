#pragma once

#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/types.hpp"

#include <utility>

namespace qui {

    struct CircleButton : Component {
        Rgba color = { 200, 200, 200, 100 };
        float radius = 6.0f;
        callback_t on_click;

        CircleButton() = default;
        CircleButton(Rgba color, float radius = 6.0f, callback_t on_click = {})
            : color(color), radius(radius), on_click(std::move(on_click)) {
        }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            const float d = radius * g_ctx.dpi_scale * 2.0f;
            return { d, d };
        }

        void render(Rectangle bounds) override {
            const float r = radius * g_ctx.dpi_scale;
            const Vector2 center = { bounds.x + r, bounds.y + r };
            const Vector2 mouse = GetMousePosition();
            const float dx = mouse.x - center.x;
            const float dy = mouse.y - center.y;
            const bool hit_test = detail::is_point_in_scissor(mouse) &&
                (dx * dx + dy * dy <= (r + 2.0f) * (r + 2.0f));

            bool hovered = false;
            bool held = false;
            const bool clicked = item_behavior(id, hit_test, &hovered, &held);

            Rgba draw_col = color;
            draw_col.a = (hovered || held) ? 180 : 100;

            detail::draw_sdf_rect({ bounds.x - 1.0f, bounds.y, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f },
                r + 1.0f, BLANK, 2.0f, apply_content_alpha(Color{ 200, 200, 200, 60 }));
            detail::draw_sdf_rect({ bounds.x, bounds.y, r * 2.0f, r * 2.0f },
                r, apply_content_alpha(draw_col.to_color()),
                1.5f, apply_content_alpha(Color{ 255, 255, 255, 40 }));

            if (clicked && on_click) on_click();
        }
    };

} // namespace qui
