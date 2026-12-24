#pragma once

#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/id.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"

#include <algorithm>
#include <cfloat>
#include <type_traits>
#include <utility>

namespace qui {

    struct ScrollViewOptions {
        float padding = 0.0f;
        float wheel_speed = 48.0f;
        bool expand_x = true;
        bool expand_y = true;
        // Keep clipping and padding, but give the viewport height to a child that handles scrolling.
        bool scrollable = true;
    };

    struct ScrollView : Component {
        Child content;
        ScrollViewOptions options;

        float scroll_y = 0.0f;
        float content_h = 0.0f;
        bool dragging_bar = false;
        float drag_offset = 0.0f;

        template <typename T>
            requires std::is_base_of_v<Component, std::remove_cvref_t<T>>
        explicit ScrollView(T&& child, ScrollViewOptions opts = {})
            : content(make_child(std::forward<T>(child))), options(std::move(opts)) {
        }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float inner_w = std::max(0.0f, available_w - pad * 2.0f);
            const LayoutSize sz = content ? content->measure(inner_w, FLT_MAX) : LayoutSize{};
            const float h = (available_h > 0.0f && available_h < FLT_MAX * 0.5f)
                ? std::min(available_h, sz.height + pad * 2.0f)
                : (sz.height + pad * 2.0f);
            return { options.expand_x ? available_w : (sz.width + pad * 2.0f), h };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float inner_x = bounds.x + pad;
            const float inner_y = bounds.y + pad;
            const float inner_w = std::max(0.0f, bounds.width - pad * 2.0f);
            const float view_h = std::max(0.0f, bounds.height - pad * 2.0f);

            content_h = options.scrollable && content ? content->measure(inner_w, FLT_MAX).height : view_h;
            const float max_scroll = std::max(0.0f, content_h - view_h);

            if (is_rect_hovered(bounds) && max_scroll > 0.5f) {
                const float wheel = GetMouseWheelMove();
                if (wheel != 0.0f) scroll_y -= wheel * options.wheel_speed * s;
            }
            scroll_y = std::clamp(scroll_y, 0.0f, max_scroll);

            // Claim a thumb press before the content can treat it as a background click.
            Rectangle thumb_rect{};
            bool thumb_hovered = false;
            if (max_scroll > 1.0f) {
                const float bar_w = g_style.scrollbar_size;
                const float track_y = bounds.y + 4.0f * s;
                const float track_h = std::max(1.0f, bounds.height - 8.0f * s);
                const float thumb_h = std::max(24.0f * s, track_h * (view_h / std::max(1.0f, content_h)));
                const float thumb_y = track_y + (track_h - thumb_h) * (scroll_y / max_scroll);
                thumb_rect = { bounds.x + bounds.width - bar_w, thumb_y, bar_w, thumb_h };

                const widget_id_t bar_id = hash_id_with_seed("VScrollBar", id);
                const bool bar_allow_hover = (g_ctx.active_item_id == 0 && (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
                    || (g_ctx.active_item_id == bar_id);
                thumb_hovered = bar_allow_hover && is_rect_hovered({ thumb_rect.x - 5.0f * s, thumb_rect.y, thumb_rect.width + 7.0f * s, thumb_rect.height });

                if (thumb_hovered && g_ctx.active_item_id == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    dragging_bar = true;
                    drag_offset = GetMousePosition().y - thumb_y;
                    g_ctx.active_item_id = bar_id;
                }
                if (dragging_bar) {
                    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                        thumb_rect.y = std::clamp(GetMousePosition().y - drag_offset, track_y, track_y + track_h - thumb_h);
                        scroll_y = ((thumb_rect.y - track_y) / std::max(1.0f, track_h - thumb_h)) * max_scroll;
                    }
                    else {
                        dragging_bar = false;
                    }
                }
                mark_item_interaction(thumb_hovered, dragging_bar);
            }

            detail::push_scissor(bounds);
            if (content) {
                content->render({ inner_x, inner_y - scroll_y, inner_w, std::max(view_h, content_h) });
            }
            detail::pop_scissor();

            if (max_scroll > 1.0f) {
                const Rgba grab_col = dragging_bar
                    ? g_style.color(ColorSlot::ScrollbarGrabActive)
                    : (thumb_hovered ? g_style.color(ColorSlot::ScrollbarGrabHovered) : g_style.color(ColorSlot::ScrollbarGrab));
                detail::draw_sdf_rect(thumb_rect, thumb_rect.width * 0.5f, apply_content_alpha(grab_col.to_color()));
            }
        }
    };

} // namespace qui
