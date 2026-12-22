#pragma once

#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "label.hpp"

#include <algorithm>
#include <cfloat>
#include <utility>

namespace qui {

    struct ButtonOptions {
        float width = 0.0f;
        float height = 0.0f;
        bool expand_x = false;
        Profile profile = Profile::Primary;
        bool disabled = false;
        callback_t on_click;
    };

    struct Button : Component {
        Label label;
        ButtonOptions options;
        callback_t on_click;
        float hover_anim = 0.0f;

        explicit Button(Label label = "", ButtonOptions opts = {})
            : label(std::move(label)), options(std::move(opts)) {
            on_click = std::move(options.on_click);
            options.on_click = {};
        }

        bool expands_x() const override { return options.expand_x && options.width <= 0.0f; }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            float font_size = 16.0f;
            current_font(&font_size);
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
            const float w = (options.width > 0.0f) ? (options.width * s) : (lbl_sz.width + g_style.frame_padding.x * 2.0f);
            const float h = (options.height > 0.0f) ? (options.height * s) : (std::max(font_size, lbl_sz.height) + g_style.frame_padding.y * 2.0f);
            return { w, h };
        }

        void render(Rectangle bounds) override {
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);

            bool hovered = false;
            bool active = false;
            const bool clicked = !options.disabled && item_behavior(id, is_rect_hovered(bounds), &hovered, &active);

            const float target = (!options.disabled && hovered) ? 1.0f : 0.0f;
            hover_anim += (target - hover_anim) * std::clamp(std::min(GetFrameTime(), 0.05f) * 12.0f, 0.0f, 1.0f);
            if (hover_anim < 0.001f) hover_anim = 0.0f;
            if (hover_anim > 0.999f) hover_anim = 1.0f;

            const Vector2 center = { bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f };
            const float scale = options.disabled ? 1.0f : (1.0f - (0.03f * hover_anim + (active ? 0.01f : 0.0f)));
            const Rectangle box = {
                center.x - bounds.width * 0.5f * scale,
                center.y - bounds.height * 0.5f * scale,
                bounds.width * scale,
                bounds.height * scale
            };

            Rgba col;
            Rgba border = g_style.color(ColorSlot::Border);
            if (options.profile == Profile::Neutral) {
                const Rgba ink = g_style.color(ColorSlot::Text);
                col = ink.with_alpha(active ? 0.12f : 0.06f * hover_anim);
                if (!options.disabled)
                    border = Rgba::lerp(border, ink, 0.12f + 0.16f * hover_anim);
            }
            else if (options.disabled) {
                col = g_style.color(ColorSlot::ButtonDisabled);
            }
            else if (options.profile == Profile::Error) {
                col = active
                    ? g_style.color(ColorSlot::ErrorActive)
                    : Rgba::lerp(g_style.color(ColorSlot::Error), g_style.color(ColorSlot::ErrorHovered), hover_anim);
            }
            else {
                col = active
                    ? g_style.color(ColorSlot::ButtonActive)
                    : Rgba::lerp(g_style.color(ColorSlot::Button), g_style.color(ColorSlot::ButtonHovered), hover_anim);
            }

            detail::draw_sdf_rect(box, g_style.frame_rounding * scale, apply_content_alpha(col.to_color()),
                g_style.frame_border_size, apply_content_alpha(border.to_color()));

            const Rectangle lbl_rect = {
                center.x - lbl_sz.width * 0.5f,
                center.y - lbl_sz.height * 0.5f,
                lbl_sz.width,
                lbl_sz.height
            };
            const Rgba disabled_col = g_style.color(ColorSlot::TextDisabled);
            label.render(lbl_rect, options.disabled ? &disabled_col : nullptr);

            if (clicked && on_click) on_click();
        }
    };

} // namespace qui
