#pragma once

#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../widgets/circle_button.hpp"

namespace qui {

    enum class TrafficLightAction : int {
        None = 0,
        Close = 1 << 0,
        Minimize = 1 << 1,
        Maximize = 1 << 2,
    };

    inline TrafficLightAction operator|(TrafficLightAction a, TrafficLightAction b) {
        return static_cast<TrafficLightAction>(static_cast<int>(a) | static_cast<int>(b));
    }

    inline TrafficLightAction& operator|=(TrafficLightAction& a, TrafficLightAction b) {
        a = a | b;
        return a;
    }

    inline bool has_action(TrafficLightAction value, TrafficLightAction flag) {
        return (static_cast<int>(value) & static_cast<int>(flag)) != 0;
    }

    struct TrafficLights {
        CircleButton min_btn{ Rgba(254, 188, 46, 100), 6.0f };
        CircleButton max_btn{ Rgba(40, 200, 64, 100), 6.0f };
        CircleButton close_btn{ Rgba(255, 95, 87, 100), 6.0f };
        float spacing = 8.0f;

        LayoutSize measure() const {
            const float s = g_ctx.dpi_scale;
            const float d = 12.0f * s;
            const float sp = spacing * s;
            return { d * 3.0f + sp * 2.0f, d };
        }

        TrafficLightAction render(Rectangle bounds) {
            const float s = g_ctx.dpi_scale;
            const float d = 12.0f * s;
            const float sp = spacing * s;
            const float y = bounds.y + (bounds.height - d) * 0.5f;

            TrafficLightAction action = TrafficLightAction::None;
            min_btn.on_click = [&]() { action |= TrafficLightAction::Minimize; };
            max_btn.on_click = [&]() { action |= TrafficLightAction::Maximize; };
            close_btn.on_click = [&]() { action |= TrafficLightAction::Close; };

            min_btn.render({ bounds.x, y, d, d });
            max_btn.render({ bounds.x + d + sp, y, d, d });
            close_btn.render({ bounds.x + (d + sp) * 2.0f, y, d, d });

            min_btn.on_click = {};
            max_btn.on_click = {};
            close_btn.on_click = {};
            return action;
        }
    };

} // namespace qui
