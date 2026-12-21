#pragma once

#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "label.hpp"

#include <algorithm>
#include <cfloat>
#include <utility>

namespace qui {

    struct CheckBox : Component {
        Label label;
        bool checked = false;
        callback_t on_change;

        float check_anim = 0.0f;
        float hover_anim = 0.0f;

        explicit CheckBox(Label label = "", bool initial_checked = false, callback_t on_change = {})
            : label(std::move(label)), checked(initial_checked), on_change(std::move(on_change)),
            check_anim(initial_checked ? 1.0f : 0.0f) {
        }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            float font_size = 16.0f;
            current_font(&font_size);
            const float box_sz = font_size + g_style.frame_padding.y * 2.0f;
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
            const float w = (lbl_sz.width > 0.0f) ? (box_sz + g_style.item_inner_spacing.x + lbl_sz.width) : box_sz;
            return { w, std::max(box_sz, lbl_sz.height) };
        }

        void render(Rectangle bounds) override {
            float font_size = 16.0f;
            current_font(&font_size);
            const float box_sz = font_size + g_style.frame_padding.y * 2.0f;
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
            const float total_w = (lbl_sz.width > 0.0f) ? (box_sz + g_style.item_inner_spacing.x + lbl_sz.width) : box_sz;
            const float h = std::max(box_sz, lbl_sz.height);
            const Rectangle hit_rect = { bounds.x, bounds.y, total_w, h };

            bool hovered = false;
            bool active = false;
            const bool changed = item_behavior(id, is_rect_hovered(hit_rect), &hovered, &active);
            if (changed) checked = !checked;

            const float dt = std::min(GetFrameTime(), 0.05f);
            check_anim += ((checked ? 1.0f : 0.0f) - check_anim) * std::clamp(dt * 14.0f, 0.0f, 1.0f);
            hover_anim += ((hovered ? 1.0f : 0.0f) - hover_anim) * std::clamp(dt * 10.0f, 0.0f, 1.0f);

            const Vector2 center = { hit_rect.x + box_sz * 0.5f, hit_rect.y + h * 0.5f };
            const float scale = 1.0f - (active ? 0.08f : (hover_anim * 0.02f));
            const float half_sz = (box_sz * 0.5f) * scale;
            const Rectangle box = { center.x - half_sz, center.y - half_sz, half_sz * 2.0f, half_sz * 2.0f };

            const Rgba bg_unchecked = Rgba::lerp(g_style.color(ColorSlot::FrameBg), g_style.color(ColorSlot::FrameBgHovered), hover_anim);
            const Rgba bg_checked = Rgba::lerp(g_style.color(ColorSlot::Button), g_style.color(ColorSlot::ButtonHovered), hover_anim);
            const Rgba bg_col = Rgba::lerp(bg_unchecked, bg_checked, check_anim);
            const Rgba border_col = Rgba::lerp(g_style.color(ColorSlot::Border), g_style.color(ColorSlot::Button), check_anim);
            const float rounding = std::min(g_style.frame_rounding, box_sz * 0.35f) * scale;

            detail::draw_sdf_rect(box, rounding, apply_content_alpha(bg_col.to_color()),
                g_style.frame_border_size, apply_content_alpha(border_col.to_color()));

            if (check_anim > 0.01f) {
                const Vector2 p2 = { center.x - 0.08f * box_sz, center.y + 0.18f * box_sz };
                const Vector2 p1 = { p2.x - 0.18f * box_sz, p2.y - 0.18f * box_sz };
                const Vector2 p3 = { p2.x + 0.36f * box_sz, p2.y - 0.36f * box_sz };
                const Color check_col = apply_content_alpha(
                    g_style.color(ColorSlot::CheckMark).with_alpha(std::clamp(check_anim * 2.0f, 0.0f, 1.0f)).to_color());
                const float stroke_w = std::max(2.0f, box_sz * 0.11f);

                if (check_anim <= 0.333f) {
                    const float seg_t = check_anim / 0.333f;
                    const Vector2 mid = { lerp_f(p1.x, p2.x, seg_t), lerp_f(p1.y, p2.y, seg_t) };
                    detail::draw_sdf_line(p1, mid, stroke_w, check_col);
                }
                else {
                    const float seg_t = (check_anim - 0.333f) / 0.667f;
                    const Vector2 mid = { lerp_f(p2.x, p3.x, seg_t), lerp_f(p2.y, p3.y, seg_t) };
                    detail::draw_sdf_line(p1, p2, stroke_w, check_col);
                    detail::draw_sdf_line(p2, mid, stroke_w, check_col);
                }
            }

            if (lbl_sz.width > 0.0f) {
                const Rectangle lbl_rect = {
                    hit_rect.x + box_sz + g_style.item_inner_spacing.x,
                    hit_rect.y + (h - lbl_sz.height) * 0.5f,
                    lbl_sz.width,
                    lbl_sz.height
                };
                label.render(lbl_rect);
            }

            if (changed && on_change) on_change();
        }
    };

} // namespace qui
