#pragma once

#include "../backend/fonts.hpp"
#include "../backend/icons.hpp"
#include "../backend/ui_font.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"
#include "../core/text_wrap.hpp"
#include "../core/types.hpp"
#include "icon.hpp"
#include "text.hpp"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace qui {

    struct IconedText : Component {
        icon_codepoint_t icon = 0;
        std::string content;
        TextOptions options;
        float gap = 8.0f;

        IconedText() = default;

        template <IconCode T>
        IconedText(T icon_code, std::string text, TextOptions opts = {}, float icon_gap = 8.0f)
            : icon(to_icon_codepoint(icon_code)), content(std::move(text)), options(std::move(opts)), gap(icon_gap) {
        }

        bool expands_x() const override { return options.wrap || options.expand_x; }

        LayoutSize measure_styled(float available_w, float /*available_h*/,
            TextSize default_size = TextSize::Regular, bool default_bold = false, float scale = 1.0f) const {
            const detail::UiFont* f = g_ctx.fonts.resolve(options.size, options.bold || default_bold, default_size);
            const float base_pt = f ? f->pt_size : g_ctx.default_font_size;
            const float font_size = base_pt * scale;
            const Vector2 icon_sz = detail::measure_icon_glyph(icon, base_pt, g_ctx.icon_font_weight, scale);

            if (content.empty()) return { icon_sz.x, icon_sz.y };

            const float scaled_gap = gap * g_ctx.dpi_scale * scale;
            if (!f) return { icon_sz.x, icon_sz.y };

            if (!options.wrap) {
                const Vector2 text_sz = detail::measure_ui_text(*f, content.c_str(), font_size);
                return { icon_sz.x + scaled_gap + text_sz.x, std::max(icon_sz.y, text_sz.y) };
            }

            const float text_max_w = std::max(10.0f, available_w - icon_sz.x - scaled_gap);
            const auto lines = wrap_text_lines(*f, content.c_str(), font_size, text_max_w);
            const float line_h = font_size * 1.25f;
            float widest = 0.0f;
            for (const auto& line : lines) {
                widest = std::max(widest, detail::measure_ui_text(*f, line.c_str(), font_size).x);
            }
            const float total_h = std::max(icon_sz.y, static_cast<float>(lines.size()) * line_h);
            return { icon_sz.x + scaled_gap + std::min(text_max_w, widest), total_h };
        }

        void render_styled(Rectangle bounds, const Rgba* color_override = nullptr,
            float alpha_mul = 1.0f, TextSize default_size = TextSize::Regular,
            bool default_bold = false, float scale = 1.0f) const {
            const detail::UiFont* f = g_ctx.fonts.resolve(options.size, options.bold || default_bold, default_size);
            const float base_pt = f ? f->pt_size : g_ctx.default_font_size;
            const float font_size = base_pt * scale;
            const Vector2 icon_sz = detail::measure_icon_glyph(icon, base_pt, g_ctx.icon_font_weight, scale);
            const Rgba base_col = color_override ? *color_override : options.color.value_or(g_style.color(profile_to_color_slot(options.profile)));
            const Color col = apply_content_alpha(base_col.with_alpha(alpha_mul).to_color());

            if (content.empty() || !f) {
                const float icon_y = bounds.y + (bounds.height - icon_sz.y) * 0.5f;
                detail::draw_icon_glyph(icon, { bounds.x, icon_y }, base_pt, col, g_ctx.icon_font_weight, scale);
                return;
            }

            const float scaled_gap = gap * g_ctx.dpi_scale * scale;
            const float text_x = bounds.x + icon_sz.x + scaled_gap;

            if (!options.wrap) {
                const Vector2 text_sz = detail::measure_ui_text(*f, content.c_str(), font_size);
                const float icon_y = bounds.y + (bounds.height - icon_sz.y) * 0.5f;
                const float text_y = bounds.y + (bounds.height - text_sz.y) * 0.5f;
                detail::draw_icon_glyph(icon, { bounds.x, icon_y }, base_pt, col, g_ctx.icon_font_weight, scale);
                detail::draw_ui_text(*f, content.c_str(), { text_x, text_y }, font_size, col);
                return;
            }

            const float icon_y = bounds.y + (font_size - icon_sz.y) * 0.5f;
            detail::draw_icon_glyph(icon, { bounds.x, icon_y }, base_pt, col, g_ctx.icon_font_weight, scale);

            const float text_max_w = std::max(10.0f, bounds.width - icon_sz.x - scaled_gap);
            const auto lines = wrap_text_lines(*f, content.c_str(), font_size, text_max_w);
            const float line_h = font_size * 1.25f;
            for (size_t i = 0; i < lines.size(); ++i) {
                detail::draw_ui_text(*f, lines[i].c_str(), { text_x, bounds.y + static_cast<float>(i) * line_h }, font_size, col);
            }
        }

        LayoutSize measure(float available_w, float available_h) override {
            return measure_styled(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            render_styled(bounds);
        }
    };

    using label_variant_t = std::variant<Text, IconedText, Icon>;

    struct Label {
        label_variant_t value;

        Label() : value(Text()) {}
        Label(const char* text) : value(Text(text ? text : "")) {}
        Label(std::string text) : value(Text(std::move(text))) {}
        Label(Text text) : value(std::move(text)) {}
        Label(IconedText icon_text) : value(std::move(icon_text)) {}
        Label(Icon icon) : value(std::move(icon)) {}

        const std::string& text() const {
            static const std::string empty;
            if (const auto* t = std::get_if<Text>(&value)) return t->content;
            if (const auto* it = std::get_if<IconedText>(&value)) return it->content;
            return empty;
        }

        bool has_default_profile() const {
            return std::visit([](const auto& item) {
                return !item.options.color && item.options.profile == Profile::Text;
                }, value);
        }

        Rgba resolved_color() const {
            return std::visit([](const auto& item) {
                return item.options.color.value_or(g_style.color(profile_to_color_slot(item.options.profile)));
                }, value);
        }

        LayoutSize measure(float available_w = FLT_MAX, float available_h = FLT_MAX,
            TextSize default_size = TextSize::Regular, bool default_bold = false, float scale = 1.0f) const {
            return std::visit([&](const auto& item) -> LayoutSize {
                using ItemT = std::decay_t<decltype(item)>;
                if constexpr (std::is_same_v<ItemT, Icon>) {
                    return item.measure_styled(default_size, scale);
                }
                else {
                    return item.measure_styled(available_w, available_h, default_size, default_bold, scale);
                }
                }, value);
        }

        void render(Rectangle bounds, const Rgba* color_override = nullptr,
            float alpha_mul = 1.0f, TextSize default_size = TextSize::Regular,
            bool default_bold = false, float scale = 1.0f) const {
            std::visit([&](const auto& item) {
                using ItemT = std::decay_t<decltype(item)>;
                if constexpr (std::is_same_v<ItemT, Icon>) {
                    item.render_styled(bounds, color_override, alpha_mul, default_size, scale);
                }
                else {
                    item.render_styled(bounds, color_override, alpha_mul, default_size, default_bold, scale);
                }
                }, value);
        }
    };

} // namespace qui
