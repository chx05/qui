#pragma once

#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "label.hpp"

#include <algorithm>
#include <cfloat>
#include <utility>

namespace qui {

    struct BadgeOptions {
        Profile profile = Profile::Primary;
        bool dot = true;
        float padding_x = 10.0f;
        float padding_y = 4.0f;
    };

    struct Badge : Component {
        Label label;
        BadgeOptions options;

        explicit Badge(Label label = "", BadgeOptions opts = {})
            : label(std::move(label)), options(std::move(opts)) {
        }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, true);
            const float dot_w = options.dot ? (12.0f * s) : 0.0f;
            return {
                dot_w + lbl_sz.width + options.padding_x * 2.0f * s,
                std::max(lbl_sz.height, 8.0f * s) + options.padding_y * 2.0f * s
            };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, true);
            const float dot_d = 6.0f * s;
            const float dot_gap = 6.0f * s;
            const float pad_x = options.padding_x * s;
            const float pad_y = options.padding_y * s;
            const float w = (options.dot ? (dot_d + dot_gap) : 0.0f) + lbl_sz.width + pad_x * 2.0f;
            const float h = std::max(lbl_sz.height, 8.0f * s) + pad_y * 2.0f;
            const Rectangle pill = { bounds.x, bounds.y + (bounds.height - h) * 0.5f, w, h };

            const Rgba accent = g_style.color(profile_to_color_slot(options.profile));
            const Rgba bg = accent.with_alpha(0.16f);
            const Rgba border = accent.with_alpha(0.42f);
            const Rgba fg = Rgba::lerp(accent, Rgba(255, 255, 255, 255), 0.12f);

            detail::draw_sdf_rect(pill, h * 0.5f, apply_content_alpha(bg.to_color()),
                1.0f * s, apply_content_alpha(border.to_color()));

            float x = pill.x + pad_x;
            if (options.dot) {
                detail::draw_sdf_rect(
                    { x, pill.y + (h - dot_d) * 0.5f, dot_d, dot_d },
                    dot_d * 0.5f,
                    apply_content_alpha(accent.to_color())
                );
                x += dot_d + dot_gap;
            }

            label.render({ x, pill.y + (h - lbl_sz.height) * 0.5f, lbl_sz.width, lbl_sz.height },
                &fg, 1.0f, TextSize::Regular, true);
        }
    };

} // namespace qui
