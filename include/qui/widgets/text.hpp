#pragma once

#include "../backend/fonts.hpp"
#include "../backend/ui_font.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"
#include "../core/text_wrap.hpp"
#include "../core/types.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace qui {

    struct TextOptions {
        Profile profile = Profile::Text;
        TextSize size = TextSize::Default;
        bool bold = false;
        bool wrap = false;
        bool expand_x = false;
        std::optional<Rgba> color;
    };

    struct Text : Component {
        std::string content;
        TextOptions options;

        explicit Text(std::string text = "", TextOptions opts = {})
            : content(std::move(text)), options(std::move(opts)) {
        }

        bool expands_x() const override { return options.wrap || options.expand_x; }

        LayoutSize measure_styled(float available_w, float /*available_h*/,
            TextSize default_size = TextSize::Regular, bool default_bold = false, float scale = 1.0f) const {
            const detail::UiFont* f = resolve_font(default_size, default_bold);
            if (!f) return { 0.0f, 0.0f };
            const float font_size = f->pt_size * scale;

            if (!options.wrap) {
                const Vector2 sz = detail::measure_ui_text(*f, content.c_str(), font_size);
                return { sz.x, sz.y };
            }

            const float max_w = std::max(10.0f, available_w);
            const auto lines = wrap_text_lines(*f, content.c_str(), font_size, max_w);
            const float line_h = font_size * 1.25f;
            float widest = 0.0f;
            for (const auto& line : lines) {
                widest = std::max(widest, detail::measure_ui_text(*f, line.c_str(), font_size).x);
            }
            return { std::min(max_w, widest), static_cast<float>(lines.size()) * line_h };
        }

        void render_styled(Rectangle bounds, const Rgba* color_override = nullptr,
            float alpha_mul = 1.0f, TextSize default_size = TextSize::Regular,
            bool default_bold = false, float scale = 1.0f) const {
            const detail::UiFont* f = resolve_font(default_size, default_bold);
            if (!f) return;
            const float font_size = f->pt_size * scale;
            const Rgba base_col = color_override ? *color_override : options.color.value_or(g_style.color(profile_to_color_slot(options.profile)));
            const Color col = apply_content_alpha(base_col.with_alpha(alpha_mul).to_color());

            if (!options.wrap) {
                detail::draw_ui_text(*f, content.c_str(), { bounds.x, bounds.y }, font_size, col);
                return;
            }

            const float max_w = std::max(10.0f, bounds.width);
            const auto lines = wrap_text_lines(*f, content.c_str(), font_size, max_w);
            const float line_h = font_size * 1.25f;
            for (size_t i = 0; i < lines.size(); ++i) {
                detail::draw_ui_text(*f, lines[i].c_str(), { bounds.x, bounds.y + static_cast<float>(i) * line_h }, font_size, col);
            }
        }

        LayoutSize measure(float available_w, float available_h) override {
            return measure_styled(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            render_styled(bounds);
        }

    protected:
        const detail::UiFont* resolve_font(TextSize default_size = TextSize::Regular, bool default_bold = false) const {
            return g_ctx.fonts.resolve(options.size, options.bold || default_bold, default_size);
        }
    };

    struct BoldText : Text {
        explicit BoldText(std::string text = "", TextOptions opts = {})
            : Text(std::move(text), make_bold_opts(std::move(opts))) {
        }

    private:
        static TextOptions make_bold_opts(TextOptions opts) {
            opts.bold = true;
            if (opts.size == TextSize::Default) opts.size = TextSize::Title;
            return opts;
        }
    };

    struct FpsText : Text {
        std::string prefix;
        std::string suffix;

        explicit FpsText(TextOptions opts = {}, std::string prefix = "", std::string suffix = " FPS")
            : Text(prefix + "0" + suffix, std::move(opts)),
            prefix(std::move(prefix)),
            suffix(std::move(suffix)) {
        }

        LayoutSize measure(float available_w, float available_h) override {
            update_text();
            return Text::measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            update_text();
            Text::render(bounds);
        }

    private:
        void update_text() {
            content = prefix + std::to_string(GetFPS()) + suffix;
        }
    };

} // namespace qui
