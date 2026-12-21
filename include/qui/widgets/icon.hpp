#pragma once

#include "../backend/icons.hpp"
#include "../backend/ui_font.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"

#include <optional>
#include <utility>

namespace qui {

    struct IconOptions {
        Profile profile = Profile::Text;
        TextSize size = TextSize::Default;
        float custom_size = 0.0f;
        std::optional<Rgba> color;
    };

    inline float resolve_icon_pt_size(TextSize size, TextSize default_size = TextSize::Regular, float custom_size = 0.0f) {
        if (custom_size > 0.0f) return custom_size * g_ctx.dpi_scale;
        if (const detail::UiFont* f = g_ctx.fonts.resolve(size, false, default_size)) return f->pt_size;
        return g_ctx.default_font_size;
    }

    struct Icon : Component {
        icon_codepoint_t codepoint = 0;
        IconOptions options;

        Icon() = default;

        template <IconCode T>
        explicit Icon(T icon, IconOptions opts = {})
            : codepoint(to_icon_codepoint(icon)), options(std::move(opts)) {
        }

        LayoutSize measure_styled(TextSize default_size = TextSize::Regular, float scale = 1.0f) const {
            const float pt_size = resolve_icon_pt_size(options.size, default_size, options.custom_size);
            const Vector2 sz = detail::measure_icon_glyph(codepoint, pt_size, g_ctx.icon_font_weight, scale);
            return { sz.x, sz.y };
        }

        void render_styled(Rectangle bounds, const Rgba* color_override = nullptr,
            float alpha_mul = 1.0f, TextSize default_size = TextSize::Regular, float scale = 1.0f) const {
            const float pt_size = resolve_icon_pt_size(options.size, default_size, options.custom_size);
            const Vector2 sz = detail::measure_icon_glyph(codepoint, pt_size, g_ctx.icon_font_weight, scale);
            const Rgba base_col = color_override ? *color_override : options.color.value_or(g_style.color(profile_to_color_slot(options.profile)));
            const Color col = apply_content_alpha(base_col.with_alpha(alpha_mul).to_color());
            const float y = bounds.y + (bounds.height - sz.y) * 0.5f;
            detail::draw_icon_glyph(codepoint, { bounds.x, y }, pt_size, col, g_ctx.icon_font_weight, scale);
        }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            return measure_styled();
        }

        void render(Rectangle bounds) override {
            render_styled(bounds);
        }
    };

} // namespace qui
