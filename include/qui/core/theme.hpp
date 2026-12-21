#pragma once

#include "color.hpp"
#include "style.hpp"

#include <algorithm>

namespace qui {

    inline void apply_theme(const Colors& colors, float dpi_scale) {
        Style& s = g_style;
        s.window_rounding = 16.0f * dpi_scale;
        s.frame_rounding = 9.0f * dpi_scale;
        s.popup_rounding = 16.0f * dpi_scale;
        s.window_padding = { 24.0f * dpi_scale, 24.0f * dpi_scale };
        s.frame_padding = { 12.0f * dpi_scale, 8.0f * dpi_scale };
        s.item_spacing = { 10.0f * dpi_scale, 12.0f * dpi_scale };
        s.item_inner_spacing = { 10.0f * dpi_scale, 0.0f };
        s.window_border_size = 1.0f * dpi_scale;
        s.frame_border_size = 1.0f * dpi_scale;
        s.popup_border_size = 1.0f * dpi_scale;
        s.scrollbar_size = 3.0f * dpi_scale;

        const float si = std::max(0.0f, colors.shadow_intensity);
        s.window_shadow = { colors.shadow, (92.0f / 255.0f) * si, 27.0f,{ 0.0f, 6.0f } };
        s.popup_shadow = { colors.shadow, (95.0f / 255.0f) * si, 22.0f,{ 0.0f, 6.0f } };
        s.card_rounding = 14.0f * dpi_scale;
        s.card_padding = 18.0f * dpi_scale;
        s.card_shadow = { colors.shadow, 0.28f * si, 10.0f,{ 0.0f, 3.0f } };
        s.dropdown_shadow = { colors.shadow, (80.0f / 255.0f) * si, 14.0f,{ 0.0f, 4.0f } };
        s.tab_shadow = { colors.shadow, 0.18f * si, 4.0f,{ 0.0f, 1.0f } };

        const Rgba black(0, 0, 0, 255);
        const Rgba white(255, 255, 255, 255);

        s.color(ColorSlot::WindowBg) = colors.bg;
        s.color(ColorSlot::PopupBg) = Rgba::lerp(colors.bg, colors.text, 0.05f);
        s.color(ColorSlot::Border) = Rgba::lerp(colors.bg, colors.text_disabled, 0.28f).with_alpha(0.85f);
        s.color(ColorSlot::FrameBg) = Rgba::lerp(colors.bg, black, 0.24f);
        s.color(ColorSlot::FrameBgHovered) = Rgba::lerp(colors.bg, colors.text, 0.06f);
        s.color(ColorSlot::FrameBgActive) = Rgba::lerp(colors.bg, colors.text, 0.11f);
        s.color(ColorSlot::Button) = colors.primary;
        s.color(ColorSlot::ButtonHovered) = Rgba::lerp(colors.primary, white, 0.12f);
        s.color(ColorSlot::ButtonActive) = Rgba::lerp(colors.primary, black, 0.15f);
        s.color(ColorSlot::ButtonDisabled) = colors.primary_disabled;
        s.color(ColorSlot::CheckMark) = colors.text;
        s.color(ColorSlot::Text) = colors.text;
        s.color(ColorSlot::TextDisabled) = colors.text_disabled;
        s.color(ColorSlot::Primary) = colors.primary;
        s.color(ColorSlot::DisabledPrimary) = colors.primary_disabled;
        s.color(ColorSlot::ScrollbarGrab) = colors.text_disabled;
        s.color(ColorSlot::ScrollbarGrabHovered) = colors.text.with_alpha(0.80f);
        s.color(ColorSlot::ScrollbarGrabActive) = colors.text;
        s.color(ColorSlot::TabBgInactive) = colors.bg.with_alpha(0.0f);
        s.color(ColorSlot::TabBgHover) = Rgba::lerp(colors.bg, colors.text, 0.10f).with_alpha(0.65f);
        s.color(ColorSlot::TabBgActive) = Rgba::lerp(colors.bg, colors.text, 0.16f);
        s.color(ColorSlot::TabTextInactive) = colors.text.with_alpha(0.70f);
        s.color(ColorSlot::TabTextActive) = colors.text;
        s.color(ColorSlot::Error) = colors.error;
        s.color(ColorSlot::ErrorHovered) = Rgba::lerp(colors.error, white, 0.10f);
        s.color(ColorSlot::ErrorActive) = Rgba::lerp(colors.error, white, 0.20f);
        s.color(ColorSlot::CardBg) = Rgba::lerp(colors.bg, colors.text, 0.055f);
        s.color(ColorSlot::CardBgHovered) = Rgba::lerp(colors.bg, colors.text, 0.095f);
        s.color(ColorSlot::Success) = colors.success;
        s.color(ColorSlot::Warning) = colors.warning;
    }

} // namespace qui
