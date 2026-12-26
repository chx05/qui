#pragma once

#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "../layout/list.hpp"
#include "../layout/scroll_view.hpp"
#include "button.hpp"
#include "text.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

namespace qui {

    inline void draw_modal_surface(Rectangle parent, Rectangle panel, float alpha, float scale = 1.0f) {
        const float s = g_ctx.dpi_scale * scale;
        const Shadow& shadow = g_style.popup_shadow;
        detail::draw_sdf_rect(parent, g_style.window_rounding,
            Color{ 0, 0, 0, static_cast<uint8_t>(130.0f * alpha) });
        detail::draw_sdf_rect(panel, g_style.popup_rounding * scale,
            g_style.color(ColorSlot::PopupBg).with_alpha(alpha).to_color(),
            g_style.popup_border_size, g_style.color(ColorSlot::Border).with_alpha(alpha).to_color(),
            shadow.spread * s, { shadow.offset.x * s, shadow.offset.y * s },
            shadow.effective_color(alpha).to_color());
    }

    struct Modal {
        float width = 360.0f;
        ScrollView scroll{ VerticalList{}, { .padding = 20.0f } };
        bool open = false;
        bool closing = false;
        bool child_popup = false;
        int opened_frame = -1;
        float opacity = 0.0f;
        callback_t on_escape;

        void show() {
            open = true;
            closing = child_popup = false;
            scroll.scroll_y = 0.0f;
            opened_frame = g_ctx.frame_index;
            g_ctx.popup_active_this_frame = true;
            g_ctx.focused_input_id = 0;
        }

        void close() {
            closing = true;
            g_ctx.focused_input_id = 0;
        }

        static LayoutSize size_limit(Rectangle parent) {
            const float margin = 24.0f * g_ctx.dpi_scale;
            return { std::max(1.0f, parent.width - margin), std::max(1.0f, parent.height - margin) };
        }

        // Render after the background, before deferred dropdowns. The body is borrowed for this call.
        void render_overlay(Rectangle parent, Component& body, bool enabled = true) {
            if (!open) return;
            const float s = g_ctx.dpi_scale;
            const float dt = std::clamp(GetFrameTime(), 0.0f, 0.05f);
            opacity += ((closing ? 0.0f : 1.0f) - opacity) * dt * 16.0f;
            if (closing && opacity < 0.01f) {
                opacity = 0.0f;
                closing = open = false;
                return;
            }

            scroll.content = make_child(body);
            const auto limit = size_limit(parent);
            const float w = std::clamp(width * s, 1.0f, limit.width);
            const float h = scroll.measure(w, limit.height).height;
            const Rectangle panel{ parent.x + (parent.width - w) * 0.5f,
                parent.y + (parent.height - h) * 0.5f + 8.0f * s * (1.0f - opacity), w, h };
            const float alpha = g_ctx.content_alpha * opacity;
            draw_modal_surface(parent, panel, alpha);

            // Inside the modal only its own dropdowns can block the controls.
            const bool blocked = !enabled || closing || child_popup || opened_frame == g_ctx.frame_index;
            const bool previous_block = std::exchange(g_ctx.popup_active_last_frame, blocked);
            const float previous_alpha = std::exchange(g_ctx.content_alpha, alpha);
            g_ctx.popup_active_this_frame = false;
            g_ctx.input_order.clear();
            scroll.render(panel);
            scroll.content = {};
            child_popup = g_ctx.popup_active_this_frame;
            if (!child_popup && !blocked) {
                handle_input_tab_navigation();
                if (IsKeyPressed(KEY_ESCAPE)) {
                    if (on_escape) on_escape();
                    else close();
                }
            }
            g_ctx.input_order.clear();
            g_ctx.content_alpha = previous_alpha;
            g_ctx.popup_active_last_frame = previous_block;
            g_ctx.popup_active_this_frame = true;
        }
    };

    struct ConfirmModal {
        Modal modal;
        std::string title, message;
        Button cancel{ "Cancel", { .height = 38.0f, .expand_x = true, .profile = Profile::Neutral } };
        Button yes{ "Confirm", { .height = 38.0f, .expand_x = true, .profile = Profile::Error } };
        bool confirmed = false;

        void show(std::string heading, std::string question) {
            title = std::move(heading);
            message = std::move(question);
            confirmed = false;
            modal.show();
        }

        // Return true exactly once, after a positive response and the closing animation.
        bool render_overlay(Rectangle parent) {
            if (!modal.open) return false;
            cancel.on_click = [this] { modal.close(); };
            yes.on_click = [this] { confirmed = true; modal.close(); };
            VerticalList body({ .gap = 14.0f, .align = Align::Stretch },
                BoldText(title, { .size = TextSize::Title }),
                Text(message, { .profile = Profile::TextDisabled, .wrap = true }),
                HorizontalList(cancel, yes));
            modal.render_overlay(parent, body);
            return !modal.open && std::exchange(confirmed, false);
        }
    };

} // namespace qui
