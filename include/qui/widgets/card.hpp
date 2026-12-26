#pragma once

#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"

#include <algorithm>
#include <optional>
#include <type_traits>
#include <unordered_set>
#include <utility>

namespace qui {

    struct CardSelection {
        std::unordered_set<widget_id_t> ids;
        widget_id_t right_clicked = 0;

        void select_only(widget_id_t id) {
            ids.clear();
            ids.insert(id);
        }

        void toggle(widget_id_t id) {
            if (!ids.erase(id)) ids.insert(id);
        }

        void select(widget_id_t id, bool extend) {
            if (extend) toggle(id);
            else if (ids.size() == 1 && ids.contains(id)) ids.clear();
            else select_only(id);
        }

        bool allows_context_menu(widget_id_t id) const {
            return ids.empty() || ids.contains(id);
        }
    };

    struct CardOptions {
        float padding = -1.0f;
        float rounding = -1.0f;
        bool expand_x = false;
        bool expand_y = false;
        bool hover_effect = true;
        float hover_scale = 0.02f; // 0 = disabled, < 0 = shrink
        int hover_cursor = MOUSE_CURSOR_DEFAULT;
        std::optional<Profile> accent_profile;
        std::optional<Shadow> shadow;
        callback_t on_click;
        callback_t on_right_click;
        bool disabled = false;
    };

    inline void draw_card_surface(Rectangle bounds, float scale, Rgba bg, Rgba border,
        float rounding = -1.0f,
        const std::optional<Shadow>& shadow_override = std::nullopt) {
        const float s = g_ctx.dpi_scale;
        const float r = (rounding >= 0.0f) ? (rounding * s) : g_style.card_rounding;
        const Shadow& sh = shadow_override ? *shadow_override : g_style.card_shadow;

        const Vector2 center = { bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f };
        const Rectangle box = {
            center.x - bounds.width * 0.5f * scale,
            center.y - bounds.height * 0.5f * scale,
            bounds.width * scale,
            bounds.height * scale
        };

        detail::draw_sdf_rect(
            box,
            r,
            apply_content_alpha(bg.to_color()),
            g_style.frame_border_size,
            apply_content_alpha(border.to_color()),
            sh.spread * s,
            { sh.offset.x * s, sh.offset.y * s },
            apply_content_alpha(sh.effective_color().to_color()),
            apply_content_alpha(Color{ 255, 255, 255, 18 })
        );
    }

    struct Card : Component {
        Child content;
        CardOptions options;
        CardSelection* selection = nullptr; // Borrowed only while rendering in a selectable grid.
        callback_t on_click_cb;
        callback_t on_right_click_cb;

        float hover_anim = 0.0f;
        float hover_scale = 0.02f;
        int hover_cursor = MOUSE_CURSOR_DEFAULT;
        bool is_hovered = false;

        float draw_scale = 1.0f;
        Rgba draw_bg = {};
        Rgba draw_border = {};
        Rgba draw_accent = {};

        explicit Card(CardOptions opts = {})
            : options(std::move(opts)) {
            init_options();
        }

        template <typename T>
            requires std::is_base_of_v<Component, std::remove_cvref_t<T>>
        explicit Card(T&& child, CardOptions opts = {})
            : content(make_child(std::forward<T>(child))), options(std::move(opts)) {
            init_options();
        }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        virtual void on_click() {
            if (on_click_cb) on_click_cb();
        }

        virtual void on_right_click() {
            if (on_right_click_cb) on_right_click_cb();
        }

        // Update hover_anim in [0, 1] each frame for both fade-in and fade-out.
        virtual void on_hover() {
            draw_scale = 1.0f + hover_scale * hover_anim;
            draw_bg = Rgba::lerp(draw_bg, g_style.color(ColorSlot::CardBgHovered), hover_anim);
            if (is_hovered && (selection || hover_cursor != MOUSE_CURSOR_DEFAULT)) {
                g_ctx.requested_cursor = hover_cursor == MOUSE_CURSOR_DEFAULT ? MOUSE_CURSOR_POINTING_HAND : hover_cursor;
            }
        }

        void render_selectable(Rectangle bounds, CardSelection& state) {
            struct RestoreSelection {
                Card& card;
                CardSelection* previous;
                ~RestoreSelection() { card.selection = previous; }
            } restore{ *this, std::exchange(selection, &state) };
            render(bounds);
        }

        virtual LayoutSize measure_content(float available_w, float available_h) {
            return content ? content->measure(available_w, available_h) : LayoutSize{};
        }

        virtual void render_content(Rectangle inner) {
            if (content) content->render(inner);
        }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const float pad = (options.padding >= 0.0f) ? (options.padding * s) : g_style.card_padding;
            const float accent_pad = options.accent_profile ? (4.0f * s) : 0.0f;
            const float inner_w = std::max(0.0f, available_w - pad * 2.0f - accent_pad);
            const float inner_h = std::max(0.0f, available_h - pad * 2.0f);
            const LayoutSize sz = measure_content(inner_w, inner_h);
            return { sz.width + pad * 2.0f + accent_pad, sz.height + pad * 2.0f };
        }

        void render(Rectangle bounds) override {
            detail::ScopedInputBlock block(options.disabled);
            const float s = g_ctx.dpi_scale;
            const float pad = (options.padding >= 0.0f) ? (options.padding * s) : g_style.card_padding;
            const float accent_pad = options.accent_profile ? (4.0f * s) : 0.0f;
            const bool in_card = is_rect_hovered(bounds);

            const float dt = std::min(GetFrameTime(), 0.05f);
            const float target = (options.hover_effect && in_card) ? 1.0f : 0.0f;
            hover_anim += (target - hover_anim) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
            if (hover_anim < 0.001f) hover_anim = 0.0f;
            if (hover_anim > 0.999f) hover_anim = 1.0f;

            is_hovered = in_card;
            draw_scale = 1.0f;
            draw_bg = g_style.color(ColorSlot::CardBg);
            draw_border = g_style.color(ColorSlot::Border).with_alpha(0.65f);
            draw_accent = options.accent_profile
                ? g_style.color(profile_to_color_slot(*options.accent_profile))
                : g_style.color(ColorSlot::Primary);

            on_hover();
            if (selection && selection->ids.contains(id)) draw_border = g_style.color(ColorSlot::Text);

            const float alpha = g_ctx.content_alpha;
            const auto input_count = g_ctx.input_order.size();
            if (options.disabled) g_ctx.content_alpha *= 0.5f;
            draw_card_surface(bounds, draw_scale, draw_bg, draw_border, options.rounding, options.shadow);

            const bool prev_hovered = g_ctx.any_item_hovered;
            const widget_id_t prev_active_l = g_ctx.active_item_id;
            const widget_id_t prev_active_r = g_ctx.active_right_item_id;

            render_content({
                bounds.x + pad + accent_pad,
                bounds.y + pad,
                std::max(0.0f, bounds.width - pad * 2.0f - accent_pad),
                std::max(0.0f, bounds.height - pad * 2.0f)
                });
            if (options.disabled) {
                g_ctx.content_alpha = alpha;
                g_ctx.input_order.resize(input_count);
            }

            const bool child_hovered = !prev_hovered && g_ctx.any_item_hovered;
            const bool child_claimed_l = (g_ctx.active_item_id != prev_active_l) ||
                (g_ctx.active_item_id != 0 && g_ctx.active_item_id != id);
            const bool child_claimed_r = (g_ctx.active_right_item_id != prev_active_r) ||
                (g_ctx.active_right_item_id != 0 && g_ctx.active_right_item_id != id);

            bool l_hov = false, l_held = false;
            const bool l_clicked = item_behavior(id, in_card && !child_hovered && !child_claimed_l, &l_hov, &l_held, MOUSE_BUTTON_LEFT);
            bool r_hov = false, r_held = false;
            const bool r_clicked = item_behavior(id, in_card && !child_hovered && !child_claimed_r, &r_hov, &r_held, MOUSE_BUTTON_RIGHT);

            if (l_clicked) {
                if (selection) {
                    const bool extend = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
                    selection->select(id, extend);
                }
                on_click();
            }
            if (r_clicked && (!selection || selection->allows_context_menu(id))) {
                if (selection) selection->right_clicked = id;
                on_right_click();
            }
        }

    private:
        void init_options() {
            on_click_cb = std::move(options.on_click);
            on_right_click_cb = std::move(options.on_right_click);
            options.on_click = {};
            options.on_right_click = {};
            hover_scale = options.hover_scale;
            hover_cursor = (options.hover_cursor == MOUSE_CURSOR_DEFAULT && on_click_cb)
                ? MOUSE_CURSOR_POINTING_HAND
                : options.hover_cursor;
        }
    };

} // namespace qui
