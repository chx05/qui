#pragma once

#include "../backend/fonts.hpp"
#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../backend/ui_font.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "detail/text_edit.hpp"
#include "icon.hpp"
#include "label.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace qui {

    constexpr const char* PASSWORD_HINT =
        "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2"
        "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2"
        "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2";

    struct TextBoxOptions {
        std::string hint;
        bool hide_content = false;
        size_t max_length = 256;
        bool expand_x = true;
        float width = 0.0f;
        callback_t on_submit;
        callback_t on_change;
        icon_codepoint_t leading_icon = 0;
        text_validator_t validator;
        bool disabled = false;
    };

    struct TextBox : Component {
        std::string content;
        TextBoxOptions options;
        callback_t on_submit;
        callback_t on_change;

        int cursor = 0;
        int sel_anchor = 0;
        float scroll_x = 0.0f;
        float blink_timer = 0.0f;
        float hover_anim = 0.0f;
        float focus_anim = 0.0f;
        bool dragging = false;
        bool touched = false;

        explicit TextBox(TextBoxOptions opts = {})
            : options(std::move(opts)) {
            on_submit = std::move(options.on_submit);
            on_change = std::move(options.on_change);
            options.on_submit = {};
            options.on_change = {};
        }

        void clear() {
            content.clear();
            cursor = 0;
            sel_anchor = 0;
            scroll_x = 0.0f;
            blink_timer = 0.0f;
            dragging = false;
        }

        bool expands_x() const override { return options.expand_x && options.width <= 0.0f; }

        LayoutSize measure(float available_w, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            float font_size = 16.0f;
            current_font(&font_size);
            const float h = font_size + g_style.frame_padding.y * 2.0f;
            const float w = (options.width > 0.0f) ? (options.width * s) : std::max(40.0f * s, available_w);
            return { w, h };
        }

        void render(Rectangle bounds) override {
            render_input(bounds);
        }

        // Final validation can be stricter than the edits allowed while typing.
        virtual bool is_valid() const { return true; }

        virtual bool show_error_border() const {
            return touched && g_ctx.focused_input_id != id && !is_valid();
        }

    protected:
        bool render_input(Rectangle bounds) {
            return render_input(bounds, nullptr, false, options.validator);
        }

        bool render_input(Rectangle bounds, const Label* suffix, bool align_right, const text_validator_t& validator) {
            detail::ScopedDisabledInput disabled(id, options.disabled);
            if (options.disabled) dragging = false;
            else g_ctx.input_order.push_back(id);

            float font_size = 16.0f;
            const detail::UiFont* f = current_font(&font_size);

            const bool allow_hover = (g_ctx.active_item_id == 0 && (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
                || (g_ctx.active_item_id == id);
            const bool hovered = allow_hover && is_rect_hovered(bounds);
            if (hovered || dragging) g_ctx.requested_cursor = MOUSE_CURSOR_IBEAM;

            if (!is_input_blocked() && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if (hovered && g_ctx.active_item_id == 0) {
                    g_ctx.focused_input_id = id;
                    g_ctx.active_item_id = id;
                    blink_timer = 0.0f;
                    dragging = true;
                }
                else if (g_ctx.focused_input_id == id) {
                    g_ctx.focused_input_id = 0;
                }
            }
            if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) || !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                dragging = false;
            }

            const bool focused = (g_ctx.focused_input_id == id) && !is_input_blocked();
            if (focused) touched = true;
            mark_item_interaction(hovered, focused || dragging || g_ctx.active_item_id == id);

            detail::TextEdit edit{ content, cursor, sel_anchor, blink_timer };
            cursor = std::clamp(cursor, 0, edit.len);
            sel_anchor = std::clamp(sel_anchor, 0, edit.len);

            std::string display_str;
            std::vector<int> byte_to_disp(static_cast<size_t>(edit.len) + 1, 0);
            auto rebuild_display = [&]() {
                display_str.clear();
                byte_to_disp.assign(static_cast<size_t>(edit.len) + 1, 0);
                if (options.hide_content) {
                    int p = 0;
                    while (p < edit.len) {
                        byte_to_disp[static_cast<size_t>(p)] = static_cast<int>(display_str.size());
                        display_str += "\xE2\x80\xA2";
                        const int nxt = edit.next_char_pos(p);
                        for (int k = p + 1; k < nxt; ++k) {
                            byte_to_disp[static_cast<size_t>(k)] = byte_to_disp[static_cast<size_t>(p)];
                        }
                        p = nxt;
                    }
                    byte_to_disp[static_cast<size_t>(edit.len)] = static_cast<int>(display_str.size());
                }
                else {
                    display_str = content;
                    for (int k = 0; k <= edit.len; ++k) byte_to_disp[static_cast<size_t>(k)] = k;
                }
                };
            rebuild_display();

            auto measure_display_prefix = [&](int byte_idx) -> float {
                if (!f || byte_idx <= 0) return 0.0f;
                const int disp_idx = byte_to_disp[static_cast<size_t>(std::clamp(byte_idx, 0, edit.len))];
                const std::string sub = display_str.substr(0, static_cast<size_t>(disp_idx));
                return detail::measure_ui_text(*f, sub.c_str(), font_size).x;
                };

            auto byte_from_local_x = [&](float target_x) -> int {
                int best_byte = 0;
                float best_dist = fabsf(target_x);
                int p = 0;
                while (p <= edit.len) {
                    const float px = measure_display_prefix(p);
                    const float d = fabsf(px - target_x);
                    if (d <= best_dist) {
                        best_dist = d;
                        best_byte = p;
                    }
                    if (p == edit.len) break;
                    p = edit.next_char_pos(p);
                }
                return best_byte;
                };

            const float icon_space = options.leading_icon ? font_size + 8.0f * g_ctx.dpi_scale : 0.0f;
            const float pad_x = g_style.frame_padding.x + icon_space;
            const float inner_w = std::max(1.0f, bounds.width - pad_x - g_style.frame_padding.x);
            const LayoutSize unit = suffix ? suffix->measure() : LayoutSize{};
            const float unit_w = std::min(unit.width, inner_w * 0.5f);
            const float unit_space = suffix ? unit_w + 8.0f * g_ctx.dpi_scale : 0.0f;
            const float text_area_w = std::max(1.0f, inner_w - unit_space);
            const auto origin = [&](float width) {
                const float offset = align_right ? std::max(0.0f, text_area_w - width - 2.0f) : 0.0f;
                return bounds.x + pad_x + offset - scroll_x;
            };

            if (focused && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || (dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT)))) {
                const float local_x = GetMousePosition().x - origin(measure_display_prefix(edit.len));
                const int hit = byte_from_local_x(local_x);
                cursor = hit;
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !IsKeyDown(KEY_LEFT_SHIFT) && !IsKeyDown(KEY_RIGHT_SHIFT)) {
                    sel_anchor = hit;
                }
                blink_timer = 0.0f;
            }

            if (focused) {
                edit.handle_keyboard(options.max_length, options.hide_content, validator);
                rebuild_display();
            }

            const float cursor_x = measure_display_prefix(cursor);
            if (cursor_x - scroll_x > text_area_w - 2.0f) scroll_x = cursor_x - text_area_w + 2.0f;
            if (cursor_x - scroll_x < 0.0f) scroll_x = cursor_x;
            const float total_w = measure_display_prefix(edit.len);
            scroll_x = std::clamp(scroll_x, 0.0f, std::max(0.0f, total_w - text_area_w + 2.0f));
            const float text_x = origin(total_w);

            const float dt = std::min(GetFrameTime(), 0.05f);
            blink_timer += dt;
            if (blink_timer > 1.06f) blink_timer -= 1.06f;

            const Rgba bg = detail::animate_frame_background(hover_anim, focus_anim, hovered, focused, dt);
            const Rgba border = show_error_border() ? g_style.color(ColorSlot::Error)
                : Rgba::lerp(g_style.color(ColorSlot::Border), g_style.color(ColorSlot::Button), focus_anim * 0.85f);

            detail::draw_sdf_rect(bounds, g_style.frame_rounding, apply_content_alpha(bg.to_color()),
                g_style.frame_border_size, apply_content_alpha(border.to_color()));

            if (options.leading_icon) {
                Icon(options.leading_icon, { .profile = Profile::TextDisabled }).render(
                    { bounds.x + g_style.frame_padding.x, bounds.y, font_size, bounds.height });
            }
            if (suffix) {
                const float x = bounds.x + bounds.width - g_style.frame_padding.x - unit_w;
                detail::push_scissor({ x, bounds.y, unit_w, bounds.height });
                suffix->render({ x, bounds.y + (bounds.height - unit.height) * 0.5f, unit_w, unit.height });
                detail::pop_scissor();
            }
            detail::push_scissor({ bounds.x + pad_x, bounds.y, text_area_w, bounds.height });
            const float text_y = bounds.y + (bounds.height - font_size) * 0.5f;

            if (focused && cursor != sel_anchor) {
                const float x0 = text_x + measure_display_prefix(std::min(cursor, sel_anchor));
                const float x1 = text_x + measure_display_prefix(std::max(cursor, sel_anchor));
                detail::draw_sdf_rect({ x0, bounds.y + 5.0f, std::max(1.0f, x1 - x0), bounds.height - 10.0f },
                    3.0f, apply_content_alpha(g_style.color(ColorSlot::Button).with_alpha(0.45f).to_color()));
            }

            if (f) {
                if (edit.len == 0 && !options.hint.empty()) {
                    const float hint_w = align_right ? detail::measure_ui_text(*f, options.hint.c_str(), font_size).x : 0.0f;
                    detail::draw_ui_text(*f, options.hint.c_str(), { origin(hint_w), text_y }, font_size,
                        apply_content_alpha(g_style.color(ColorSlot::TextDisabled).to_color()));
                }
                else if (!display_str.empty()) {
                    detail::draw_ui_text(*f, display_str.c_str(), { text_x, text_y },
                        font_size, apply_content_alpha(g_style.color(ColorSlot::Text).to_color()));
                }
            }

            if (focused && blink_timer < 0.53f) {
                const float cx = text_x + cursor_x;
                detail::draw_sdf_line({ cx, bounds.y + 6.0f }, { cx, bounds.y + bounds.height - 6.0f },
                    1.5f, apply_content_alpha(g_style.color(ColorSlot::Text).to_color()));
            }
            detail::pop_scissor();

            if (edit.text_changed && on_change) on_change();
            if (edit.submitted && on_submit) on_submit();
            return edit.submitted;
        }
    };

} // namespace qui
