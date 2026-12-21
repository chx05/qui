#pragma once

#include "../backend/ui_font.hpp"
#include "types.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace qui {

    struct FontSet {
        const detail::UiFont* regular = nullptr;
        const detail::UiFont* super_regular = nullptr;
        const detail::UiFont* regular_bold = nullptr;
        const detail::UiFont* super_regular_bold = nullptr;
        const detail::UiFont* title = nullptr;
        const detail::UiFont* super_title = nullptr;

        const detail::UiFont* resolve(TextSize size, bool bold = false, TextSize default_size = TextSize::Regular) const {
            const TextSize effective = (size == TextSize::Default) ? default_size : size;
            switch (effective) {
            case TextSize::SuperRegular:
                return bold ? (super_regular_bold ? super_regular_bold : (title ? title : regular))
                    : (super_regular ? super_regular : regular);
            case TextSize::Title:
                return title ? title : regular;
            case TextSize::SuperTitle:
                return super_title ? super_title : (title ? title : regular);
            case TextSize::Regular:
            case TextSize::Default:
            default:
                return bold ? (regular_bold ? regular_bold : (title ? title : regular))
                    : regular;
            }
        }
    };

    struct UiContext {
        std::vector<std::pair<const detail::UiFont*, float>> font_stack;
        FontSet fonts;
        float default_font_size = 16.0f;
        float dpi_scale = 1.0f;
        float icon_font_weight = 0.0f;

        float content_alpha = 1.0f;
        int frame_index = 0;

        bool any_item_hovered = false;
        bool any_item_active = false;

        widget_id_t focused_input_id = 0;
        widget_id_t active_item_id = 0;
        widget_id_t active_right_item_id = 0;
        std::vector<widget_id_t> input_order;
        int requested_cursor = MOUSE_CURSOR_DEFAULT;

        bool popup_active_last_frame = false;
        bool popup_active_this_frame = false;
        bool bypass_popup_block = false;
        Rectangle overlay_bounds = {};
        std::vector<overlay_fn_t> deferred_overlays;

        bool dragging_window = false;
        Vector2 drag_start_mouse_screen = {};
        Vector2 drag_start_win_pos = {};

        double last_header_click_time = -10.0;
    };

    inline UiContext g_ctx;

    inline const detail::UiFont* current_font(float* out_size = nullptr) {
        if (!g_ctx.font_stack.empty()) {
            const auto& top = g_ctx.font_stack.back();
            if (out_size) *out_size = (top.second > 0.0f) ? top.second : (top.first ? top.first->pt_size : g_ctx.default_font_size);
            return top.first;
        }
        if (out_size) *out_size = g_ctx.fonts.regular ? g_ctx.fonts.regular->pt_size : g_ctx.default_font_size;
        return g_ctx.fonts.regular;
    }

    inline void push_font(const detail::UiFont* font, float size = -1.0f) {
        const float sz = (size > 0.0f) ? size : (font ? font->pt_size : g_ctx.default_font_size);
        g_ctx.font_stack.push_back({ font, sz });
    }

    inline void pop_font() {
        if (!g_ctx.font_stack.empty()) g_ctx.font_stack.pop_back();
    }

    inline Color apply_content_alpha(Color c) {
        if (g_ctx.content_alpha >= 0.999f) return c;
        c.a = static_cast<uint8_t>(std::clamp(static_cast<float>(c.a) * g_ctx.content_alpha, 0.0f, 255.0f));
        return c;
    }

} // namespace qui
