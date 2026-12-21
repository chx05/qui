#pragma once

#include "../backend/fonts.hpp"
#include "../backend/shapes.hpp"
#include "../backend/ui_font.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/id.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "label.hpp"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <utility>

namespace qui {

    struct NoticeModal {
        Label title = "Error";
        Label message;
        bool open = false;
        bool closing = false;
        int opened_frame = -1;
        float t = 0.0f;
        float ok_hover = 0.0f;

        void show(Label msg, Label modal_title = "Error") {
            message = std::move(msg);
            title = std::move(modal_title);
            open = true;
            closing = false;
            opened_frame = g_ctx.frame_index;
            g_ctx.popup_active_this_frame = true;
            g_ctx.focused_input_id = 0;
        }

        bool is_open() const { return open || closing; }

        void render_overlay(Rectangle parent_rect) {
            if (!open && !closing) {
                t = 0.0f;
                return;
            }

            const float s = g_ctx.dpi_scale;
            g_ctx.popup_active_this_frame = true;
            const float dt = std::min(GetFrameTime(), 0.05f);
            const float target = closing ? 0.0f : 1.0f;
            t += (target - t) * std::clamp(dt * 14.0f, 0.0f, 1.0f);

            const detail::UiFont* body_font = current_font();
            const float body_size = body_font ? body_font->pt_size : (16.0f * s);
            const float pad = g_style.window_padding.x;

            const LayoutSize title_sz = title.measure(FLT_MAX, FLT_MAX, TextSize::Title, true);
            const LayoutSize msg_sz = message.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
            const float modal_w = std::max(260.0f * s, std::max(title_sz.width, msg_sz.width) + pad * 2.0f);
            const float btn_h = 38.0f * s;
            const float gap = 5.0f * s;
            const float modal_h = pad + title_sz.height + g_style.item_spacing.y + msg_sz.height + g_style.item_spacing.y + gap + btn_h + pad;

            const float center_x = parent_rect.x + parent_rect.width * 0.5f;
            const float center_y = parent_rect.y + parent_rect.height * 0.5f;
            const float scale = 0.80f + 0.20f * t;

            const Rectangle modal_rect = { center_x - modal_w * 0.5f, center_y - modal_h * 0.5f, modal_w, modal_h };
            const Rectangle ok_rect = {
                modal_rect.x + pad,
                modal_rect.y + modal_h - pad - btn_h,
                modal_w - pad * 2.0f,
                btn_h
            };

            g_ctx.bypass_popup_block = true;
            const bool just_opened = (opened_frame == g_ctx.frame_index);
            const widget_id_t ok_id = hash_id_with_seed("NoticeModalOk", 0x9E3779B9u);
            bool ok_hovered = false;
            bool ok_active = false;
            bool ok_clicked = item_behavior(ok_id, !just_opened && !closing && is_rect_hovered(ok_rect), &ok_hovered, &ok_active);
            if (!just_opened && !closing && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) {
                ok_clicked = true;
            }
            if (ok_clicked) closing = true;
            g_ctx.bypass_popup_block = false;

            ok_hover += ((ok_hovered ? 1.0f : 0.0f) - ok_hover) * std::clamp(dt * 12.0f, 0.0f, 1.0f);

            const float alpha = std::clamp(t, 0.0f, 1.0f);
            const float ok_scale = 1.0f - (0.03f * ok_hover + (ok_active ? 0.01f : 0.0f));
            const float ok_hover_copy = ok_hover;
            const float win_rounding = g_style.window_rounding;
            const Label title_copy = title;
            const Label msg_copy = message;

            g_ctx.deferred_overlays.push_back([=]() {
                if (alpha < 0.001f) return;

                detail::draw_sdf_rect(parent_rect, win_rounding,
                    Color{ 0, 0, 0, static_cast<uint8_t>(130.0f * alpha) });

                const Rectangle scaled_modal = {
                    center_x - (modal_w * 0.5f) * scale,
                    center_y - (modal_h * 0.5f) * scale,
                    modal_w * scale,
                    modal_h * scale
                };
                const Shadow popup_sh = g_style.popup_shadow;
                detail::draw_sdf_rect(
                    scaled_modal,
                    g_style.popup_rounding * scale,
                    g_style.color(ColorSlot::PopupBg).with_alpha(alpha).to_color(),
                    g_style.popup_border_size,
                    g_style.color(ColorSlot::Border).with_alpha(alpha).to_color(),
                    popup_sh.spread * s * scale,
                    { popup_sh.offset.x * s * scale, popup_sh.offset.y * s * scale },
                    popup_sh.effective_color(alpha).to_color()
                );

                float y = scaled_modal.y + pad * scale;
                const float x = scaled_modal.x + pad * scale;
                const float inner_w = std::max(0.0f, scaled_modal.width - pad * 2.0f * scale);
                title_copy.render({ x, y, inner_w, title_sz.height * scale }, nullptr, alpha, TextSize::Title, true, scale);
                y += (title_sz.height + g_style.item_spacing.y) * scale;

                const Rgba msg_default_col = g_style.color(ColorSlot::TextDisabled);
                msg_copy.render(
                    { x, y, inner_w, msg_sz.height * scale },
                    msg_copy.has_default_profile() ? &msg_default_col : nullptr,
                    alpha, TextSize::Regular, false, scale
                );

                const Rectangle scaled_ok = {
                    scaled_modal.x + pad * scale + (ok_rect.width * scale) * 0.5f * (1.0f - ok_scale),
                    scaled_modal.y + (modal_h - pad - btn_h) * scale + (btn_h * scale) * 0.5f * (1.0f - ok_scale),
                    ok_rect.width * scale * ok_scale,
                    btn_h * scale * ok_scale
                };
                const Rgba btn_col = ok_active
                    ? g_style.color(ColorSlot::ErrorActive)
                    : Rgba::lerp(g_style.color(ColorSlot::Error), g_style.color(ColorSlot::ErrorHovered), ok_hover_copy);
                detail::draw_sdf_rect(scaled_ok, g_style.frame_rounding * scale * ok_scale, btn_col.with_alpha(alpha).to_color(),
                    g_style.frame_border_size, g_style.color(ColorSlot::Border).with_alpha(alpha).to_color());

                if (body_font) {
                    const Vector2 ok_sz = detail::measure_ui_text(*body_font, "OK", body_size * scale);
                    detail::draw_ui_text(*body_font, "OK",
                        { scaled_ok.x + (scaled_ok.width - ok_sz.x) * 0.5f, scaled_ok.y + (scaled_ok.height - ok_sz.y) * 0.5f },
                        body_size * scale, g_style.color(ColorSlot::Text).with_alpha(alpha).to_color());
                }
                });

            if (closing && t < 0.01f) {
                open = false;
                closing = false;
                t = 0.0f;
            }
        }
    };

} // namespace qui
