#pragma once

#include "color.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace qui {

    struct Shadow {
        Rgba color = { 0, 0, 0, 255 };
        float intensity = 0.25f;
        float spread = 4.0f;
        Vector2 offset = { 0.0f, 1.0f };

        Rgba effective_color(float alpha_mul = 1.0f) const {
            const float a = std::clamp(intensity, 0.0f, 1.0f) * std::clamp(alpha_mul, 0.0f, 1.0f);
            return color.with_alpha(a);
        }
    };

    struct Colors {
        Rgba bg = { 34, 56, 67 };
        Rgba primary = { 215, 122, 97 };
        Rgba primary_disabled = { 216, 180, 160 };
        Rgba text = { 239, 241, 243 };
        Rgba text_disabled = { 219, 211, 216 };
        Rgba error = { 176, 40, 40 };
        Rgba shadow = { 0, 0, 0, 255 };
        float shadow_intensity = 1.0f;
        Rgba success = { 74, 200, 130 };
        Rgba warning = { 242, 194, 78 };
    };

    enum class ColorSlot {
        WindowBg = 0,
        PopupBg,
        Border,
        FrameBg,
        FrameBgHovered,
        FrameBgActive,
        Button,
        ButtonHovered,
        ButtonActive,
        ButtonDisabled,
        CheckMark,
        Text,
        TextDisabled,
        Primary,
        DisabledPrimary,
        ScrollbarGrab,
        ScrollbarGrabHovered,
        ScrollbarGrabActive,
        TabBgInactive,
        TabBgHover,
        TabBgActive,
        TabTextInactive,
        TabTextActive,
        Error,
        ErrorHovered,
        ErrorActive,
        CardBg,
        CardBgHovered,
        Success,
        Warning,
        Count
    };

    enum class Profile {
        Text = 0,
        TextDisabled,
        Primary,
        DisabledPrimary,
        Error,
        Success,
        Warning,
        Neutral,
    };

    enum class StyleVar {
        WindowRounding = 0,
        PopupRounding,
        ScrollbarSize,
    };

    inline ColorSlot profile_to_color_slot(Profile profile) {
        switch (profile) {
        case Profile::TextDisabled:    return ColorSlot::TextDisabled;
        case Profile::Primary:         return ColorSlot::Primary;
        case Profile::DisabledPrimary: return ColorSlot::DisabledPrimary;
        case Profile::Error:           return ColorSlot::Error;
        case Profile::Success:         return ColorSlot::Success;
        case Profile::Warning:         return ColorSlot::Warning;
        case Profile::Neutral:
        case Profile::Text:
        default:                       return ColorSlot::Text;
        }
    }

    struct Style {
        float window_rounding = 16.0f;
        float frame_rounding = 9.0f;
        float popup_rounding = 16.0f;
        float card_rounding = 14.0f;
        float card_padding = 18.0f;
        Shadow card_shadow = { { 0, 0, 0, 255 }, 0.28f, 10.0f,{ 0.0f, 3.0f } };
        Vector2 window_padding = { 24.0f, 24.0f };
        Vector2 frame_padding = { 12.0f, 8.0f };
        Vector2 item_spacing = { 10.0f, 12.0f };
        Vector2 item_inner_spacing = { 10.0f, 0.0f };
        float window_border_size = 1.0f;
        float frame_border_size = 1.0f;
        float popup_border_size = 1.0f;
        float scrollbar_size = 3.0f;
        Shadow window_shadow = { { 0, 0, 0, 255 }, 92.0f / 255.0f, 27.0f,{ 0.0f, 6.0f } };
        Shadow popup_shadow = { { 0, 0, 0, 255 }, 95.0f / 255.0f, 22.0f,{ 0.0f, 6.0f } };
        Shadow dropdown_shadow = { { 0, 0, 0, 255 }, 80.0f / 255.0f, 14.0f,{ 0.0f, 4.0f } };
        Shadow tab_shadow = { { 0, 0, 0, 255 }, 0.18f, 4.0f,{ 0.0f, 1.0f } };
        Rgba colors[static_cast<size_t>(ColorSlot::Count)] = {};

        Rgba& color(ColorSlot slot) { return colors[static_cast<size_t>(slot)]; }
        const Rgba& color(ColorSlot slot) const { return colors[static_cast<size_t>(slot)]; }
    };

    inline Style g_style;
    inline std::vector<std::pair<ColorSlot, Rgba>> g_color_stack;
    inline std::vector<std::pair<StyleVar, float>> g_float_var_stack;

    inline Style& get_style() { return g_style; }

    namespace detail {
        inline Rgba animate_frame_background(float& hover_anim, float& active_anim,
            bool hovered, bool active, float dt) {
            dt = std::min(dt, 0.05f);
            hover_anim = lerp_f(hover_anim, hovered ? 1.0f : 0.0f, dt * 12.0f);
            active_anim = lerp_f(active_anim, active ? 1.0f : 0.0f, dt * 14.0f);
            const Rgba bg = Rgba::lerp(g_style.color(ColorSlot::FrameBg), g_style.color(ColorSlot::FrameBgHovered), hover_anim);
            return Rgba::lerp(bg, g_style.color(ColorSlot::FrameBgActive), active_anim);
        }
    }

    inline void push_style_color(ColorSlot slot, Rgba color) {
        g_color_stack.push_back({ slot, g_style.color(slot) });
        g_style.color(slot) = color;
    }

    inline void pop_style_color(int count = 1) {
        while (count-- > 0 && !g_color_stack.empty()) {
            auto [slot, prev] = g_color_stack.back();
            g_color_stack.pop_back();
            g_style.color(slot) = prev;
        }
    }

    inline void push_style_var(StyleVar var, float val) {
        float prev = 0.0f;
        if (var == StyleVar::WindowRounding) { prev = g_style.window_rounding; g_style.window_rounding = val; }
        else if (var == StyleVar::PopupRounding) { prev = g_style.popup_rounding; g_style.popup_rounding = val; }
        else if (var == StyleVar::ScrollbarSize) { prev = g_style.scrollbar_size; g_style.scrollbar_size = val; }
        g_float_var_stack.push_back({ var, prev });
    }

    inline void pop_style_var(int count = 1) {
        while (count-- > 0 && !g_float_var_stack.empty()) {
            auto [var, prev] = g_float_var_stack.back();
            g_float_var_stack.pop_back();
            if (var == StyleVar::WindowRounding) g_style.window_rounding = prev;
            else if (var == StyleVar::PopupRounding) g_style.popup_rounding = prev;
            else if (var == StyleVar::ScrollbarSize) g_style.scrollbar_size = prev;
        }
    }

} // namespace qui
