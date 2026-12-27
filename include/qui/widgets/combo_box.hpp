#pragma once

#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "context_menu.hpp"
#include "label.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace qui {

    struct ComboBoxOptions {
        std::size_t selected = 0;
        float width = 0.0f;
        std::function<void(std::size_t)> on_select;
        bool disabled = false;
    };

    struct ComboBox : Component {
        ComboBoxOptions options;

        explicit ComboBox(std::vector<Label> items, ComboBoxOptions opts = {})
            : options(std::move(opts)), items(std::move(items)) {
            if (options.selected >= this->items.size()) options.selected = 0;
            for (std::size_t i = 0; i < this->items.size(); ++i)
                menu.add(this->items[i], std::to_string(i));
        }

        std::size_t selected_index() const { return options.selected; }
        const Label* selected_item() const { return options.selected < items.size() ? &items[options.selected] : nullptr; }

        void select(std::size_t index) {
            if (index >= items.size() || index == options.selected) return;
            options.selected = index;
            if (options.on_select) options.on_select(index);
        }

        LayoutSize measure(float, float) override {
            float height;
            current_font(&height);
            float width = 0.0f;
            for (const auto& item : items) {
                const auto size = item.measure();
                width = std::max(width, size.width);
                height = std::max(height, size.height);
            }
            const float s = g_ctx.dpi_scale;
            const float natural = width + g_style.frame_padding.x * 2.0f + 24.0f * s;
            return { options.width > 0 ? options.width * s : std::max(natural, 157.0f * s),
                height + 2.0f * g_style.frame_padding.y };
        }

        void render(Rectangle bounds) override {
            detail::ScopedDisabledInput disabled(id, options.disabled);
            if (options.disabled) menu.close();
            bool hovered = false, held = false;
            if (!items.empty() && item_behavior(id, is_rect_hovered(bounds), &hovered, &held))
                menu.open_below(bounds);
            if (hovered) g_ctx.requested_cursor = MOUSE_CURSOR_POINTING_HAND;
            const Rgba bg = detail::animate_frame_background(hover_anim, active_anim,
                hovered, held || menu.is_open(), GetFrameTime());
            detail::draw_sdf_rect(bounds, g_style.frame_rounding, apply_content_alpha(bg.to_color()),
                g_style.frame_border_size, apply_content_alpha(g_style.color(ColorSlot::Border).to_color()));

            const float s = g_ctx.dpi_scale;
            const float pad = g_style.frame_padding.x;
            const float x = bounds.x + bounds.width - pad - 5.0f * s;
            const float y = bounds.y + bounds.height * 0.5f;
            if (const auto* item = selected_item()) {
                const float h = item->measure().height;
                const Rectangle label = { bounds.x + pad, y - h * 0.5f,
                    std::max(0.0f, bounds.width - pad * 2.0f - 18.0f * s), h };
                detail::push_scissor(label);
                item->render(label);
                detail::pop_scissor();
            }
            const Color color = apply_content_alpha(g_style.color(ColorSlot::Text).to_color());
            for (float dx : { -4.5f, 4.5f })
                detail::draw_sdf_line({ x + dx * s, y - 2 * s }, { x, y + 2.5f * s }, 1.6f * s, color);

            menu.marked_index = options.selected;
            menu.render();
            if (auto choice = menu.take_selection()) select(static_cast<std::size_t>(std::stoull(choice->key)));
        }

    private:
        std::vector<Label> items;
        ContextMenu menu;
        float hover_anim = 0.0f;
        float active_anim = 0.0f;
    };

} // namespace qui
