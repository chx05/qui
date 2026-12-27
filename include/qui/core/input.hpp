#pragma once

#include "../backend/input.hpp"
#include "../backend/scissor.hpp"
#include "../backend/window.hpp"
#include "context.hpp"
#include "types.hpp"

#include <cmath>
#include <cstddef>
#include <utility>

namespace qui {

    inline bool is_input_blocked() {
        return g_ctx.popup_active_last_frame && !g_ctx.bypass_popup_block;
    }

    namespace detail {
        struct ScopedInputBlock {
            bool active, prev_popup, prev_bypass;
            explicit ScopedInputBlock(bool block)
                : active(block),
                prev_popup(block && std::exchange(g_ctx.popup_active_last_frame, true)),
                prev_bypass(block && std::exchange(g_ctx.bypass_popup_block, false)) {}

            ~ScopedInputBlock() {
                if (!active) return;
                g_ctx.popup_active_last_frame = prev_popup;
                g_ctx.bypass_popup_block = prev_bypass;
            }
        };

        struct ScopedDisabledInput {
            ScopedInputBlock block;
            float alpha = g_ctx.content_alpha;

            ScopedDisabledInput(widget_id_t id, bool disabled) : block(disabled) {
                if (!disabled) return;
                g_ctx.content_alpha *= 0.5f;
                if (g_ctx.focused_input_id == id) g_ctx.focused_input_id = 0;
                if (g_ctx.active_item_id == id) g_ctx.active_item_id = 0;
            }

            ~ScopedDisabledInput() {
                if (block.active) g_ctx.content_alpha = alpha;
            }
        };
    }

    inline bool is_rect_hovered(Rectangle r) {
        if (is_input_blocked() || g_ctx.dragging_window) return false;
        const Vector2 m = GetMousePosition();
        return detail::is_point_in_scissor(m) && CheckCollisionPointRec(m, r);
    }

    inline void mark_item_interaction(bool hovered, bool active) {
        if (hovered) g_ctx.any_item_hovered = true;
        if (active) g_ctx.any_item_active = true;
    }

    inline bool item_behavior(widget_id_t id, bool hit_test, bool* out_hovered, bool* out_held,
        MouseButton button = MOUSE_BUTTON_LEFT) {
        widget_id_t& active_slot = (button == MOUSE_BUTTON_RIGHT) ? g_ctx.active_right_item_id : g_ctx.active_item_id;
        const bool can_interact = !is_input_blocked() && !g_ctx.dragging_window;
        const bool allow_hover = (active_slot == 0 && (!IsMouseButtonDown(button) || IsMouseButtonPressed(button)))
            || (active_slot == id);
        const bool hovered = can_interact && hit_test && allow_hover;

        if (hovered && active_slot == 0 && IsMouseButtonPressed(button)) {
            active_slot = id;
        }

        const bool held = can_interact && (active_slot == id) && hovered && IsMouseButtonDown(button);
        const bool clicked = can_interact && (active_slot == id) && hovered && IsMouseButtonReleased(button);

        mark_item_interaction(hovered, active_slot == id);

        if (out_hovered) *out_hovered = hovered;
        if (out_held) *out_held = held;
        return clicked;
    }

    inline void begin_frame() {
        ++g_ctx.frame_index;
        g_ctx.any_item_hovered = false;
        g_ctx.any_item_active = false;
        g_ctx.requested_cursor = MOUSE_CURSOR_DEFAULT;
        g_ctx.popup_active_last_frame = g_ctx.popup_active_this_frame;
        g_ctx.popup_active_this_frame = false;
        g_ctx.bypass_popup_block = false;
        g_ctx.overlay_bounds = {};
        g_ctx.input_order.clear();
        g_ctx.deferred_overlays.clear();
    }

    inline void end_frame() {
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            g_ctx.active_item_id = 0;
            g_ctx.dragging_window = false;
        }
        if (!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            g_ctx.active_right_item_id = 0;
        }
        detail::clear_transient_input();
        detail::apply_mouse_cursor(g_ctx.requested_cursor);
    }

    inline void handle_input_tab_navigation() {
        if (is_input_blocked() || g_ctx.input_order.empty()) return;
        if (IsKeyPressed(KEY_TAB)) {
            const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            int idx = -1;
            for (int i = 0; i < static_cast<int>(g_ctx.input_order.size()); ++i) {
                if (g_ctx.input_order[static_cast<size_t>(i)] == g_ctx.focused_input_id) {
                    idx = i;
                    break;
                }
            }
            if (idx < 0) {
                g_ctx.focused_input_id = g_ctx.input_order.front();
            }
            else {
                const int n = static_cast<int>(g_ctx.input_order.size());
                g_ctx.focused_input_id = g_ctx.input_order[static_cast<size_t>((idx + (shift ? n - 1 : 1)) % n)];
            }
        }
    }

    inline void handle_window_drag(Rectangle drag_bounds, bool maximized) {
        if (maximized || drag_bounds.width <= 0.0f || drag_bounds.height <= 0.0f) {
            g_ctx.dragging_window = false;
            return;
        }

        if (!is_input_blocked() && !g_ctx.any_item_hovered && !g_ctx.any_item_active &&
            CheckCollisionPointRec(GetMousePosition(), drag_bounds) &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            g_ctx.dragging_window = true;
            g_ctx.drag_start_mouse_screen = detail::get_screen_mouse_pos();
            g_ctx.drag_start_win_pos = detail::get_app_window_pos();
        }

        if (g_ctx.dragging_window) {
            if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                const Vector2 cur_screen = detail::get_screen_mouse_pos();
                const int target_x = static_cast<int>(roundf(g_ctx.drag_start_win_pos.x + (cur_screen.x - g_ctx.drag_start_mouse_screen.x)));
                const int target_y = static_cast<int>(roundf(g_ctx.drag_start_win_pos.y + (cur_screen.y - g_ctx.drag_start_mouse_screen.y)));
                detail::set_app_window_pos(target_x, target_y);
            }
            else {
                g_ctx.dragging_window = false;
            }
        }
    }

} // namespace qui
