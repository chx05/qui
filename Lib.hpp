#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "raylib.h"
#include "rlgl.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "Lucide.hpp"

namespace qui {

    using widget_id_t = uint32_t;
    using icon_codepoint_t = uint32_t;
    using callback_t = std::function<void()>;
    using tab_select_callback_t = std::function<void(const std::string&)>;
    using overlay_fn_t = std::function<void()>;

    template <typename T>
    concept IconCode = std::is_enum_v<T> || std::is_integral_v<T>;

    template <IconCode T>
    constexpr icon_codepoint_t to_icon_codepoint(T icon) {
        return static_cast<icon_codepoint_t>(icon);
    }

    // ------------------------------------------------------------------
    // Backend declarations (implemented at the bottom of this header)
    // ------------------------------------------------------------------
    namespace detail {

        struct UiFont {
            Font font = {};
            float pt_size = 16.0f;
            bool owns_font = false;
        };

        inline bool init(bool layered_window);
        inline void shutdown();

        inline float get_fb_scale();
        inline float get_ui_scale();
        inline float get_font_dpi_scale();

        inline UiFont load_ui_font(const char* path, float pt_size, float weight = 0.0f);
        inline void unload_ui_font(UiFont& f);
        inline Vector2 measure_ui_text(const UiFont& f, const char* text, float font_size, float spacing = 0.0f);
        inline void draw_ui_text(const UiFont& f, const char* text, Vector2 pos, float font_size, Color tint, float spacing = 0.0f);

        inline bool load_icon_font_source(const char* path);
        inline void unload_icon_font_source();
        inline const UiFont* get_icon_glyph(uint32_t codepoint, float pt_size, float weight = 0.0f);
        inline Vector2 measure_icon_glyph(uint32_t codepoint, float pt_size, float weight = 0.0f, float scale = 1.0f);
        inline void draw_icon_glyph(uint32_t codepoint, Vector2 pos, float pt_size, Color tint, float weight = 0.0f, float scale = 1.0f);

        inline void push_scissor(Rectangle rect);
        inline std::optional<Rectangle> current_scissor();
        inline void pop_scissor();
        inline bool is_point_in_scissor(Vector2 p);

        inline void draw_sdf_rect(Rectangle box, float radius, Color fill_color,
            float border_width = 0.0f, Color border_color = BLANK,
            float shadow_spread = 0.0f, Vector2 shadow_offset = { 0.0f, 0.0f }, Color shadow_color = BLANK,
            Color rim_color = BLANK);
        inline void draw_sdf_line(Vector2 a, Vector2 b, float thickness, Color color);

        inline void begin_ui_frame(Rectangle box, bool maximized, bool pop);
        inline void end_ui_frame();
        inline void begin_pop_pass();
        inline void end_pop_pass(Vector2 center, float alpha, float scale);

        inline void begin_ui_blend();
        inline void end_ui_blend();

        inline Vector2 get_screen_mouse_pos();
        inline Vector2 get_app_window_pos();
        inline void set_app_window_pos(int x, int y);
        inline void set_app_window_size(int logical_w, int logical_h);
        inline void set_app_window_title(const std::string& title);
        inline void center_window_on_current_monitor(int logical_w, int logical_h);
        inline void fit_window_to_monitor_work_area(int inset_logical);
        inline void minimize_app_window();
        inline void maximize_app_window();
        inline void restore_app_window();
        inline bool is_app_maximized();
        inline bool should_close_app();
        inline void apply_mouse_cursor(int cursor);
        inline bool is_home_key_pressed();
        inline bool is_end_key_pressed();
        inline bool is_home_end_shift_forced();
        inline bool is_num_lock_on();
        inline void clear_transient_input();

        inline void enable_dpi_awareness();

    } // namespace detail

    // ------------------------------------------------------------------
    // Math, color & identifiers
    // ------------------------------------------------------------------

    struct Rgba {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t a = 255;

        constexpr Rgba(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0, uint8_t a = 255)
            : r(r), g(g), b(b), a(a) {
        }

        static Rgba from_float(float r, float g, float b, float a = 1.0f) {
            auto clamp_byte = [](float v) -> uint8_t {
                return static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
                };
            return Rgba(clamp_byte(r), clamp_byte(g), clamp_byte(b), clamp_byte(a));
        }

        Color to_color() const { return Color{ r, g, b, a }; }

        static Rgba lerp(Rgba a, Rgba b, float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            return Rgba(
                static_cast<uint8_t>(a.r + (b.r - a.r) * t + 0.5f),
                static_cast<uint8_t>(a.g + (b.g - a.g) * t + 0.5f),
                static_cast<uint8_t>(a.b + (b.b - a.b) * t + 0.5f),
                static_cast<uint8_t>(a.a + (b.a - a.a) * t + 0.5f)
            );
        }

        Rgba with_alpha(float alpha_mul) const {
            return Rgba(r, g, b, static_cast<uint8_t>(std::clamp(static_cast<float>(a) * alpha_mul, 0.0f, 255.0f)));
        }
    };

    inline float lerp_f(float a, float b, float t) {
        return a + (b - a) * std::clamp(t, 0.0f, 1.0f);
    }

    inline widget_id_t hash_id(const char* str) {
        widget_id_t h = 2166136261u;
        if (!str) return h;
        while (*str) {
            h ^= static_cast<uint8_t>(*str++);
            h *= 16777619u;
        }
        return h;
    }

    inline widget_id_t hash_id_with_seed(const char* str, widget_id_t seed) {
        widget_id_t h = 2166136261u ^ seed;
        if (str) {
            while (*str) {
                h ^= static_cast<uint8_t>(*str++);
                h *= 16777619u;
            }
        }
        return h;
    }

    inline widget_id_t next_widget_id() {
        static widget_id_t counter = 1u;
        return counter++;
    }

    // ------------------------------------------------------------------
    // Palette, enums & theme style
    // ------------------------------------------------------------------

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
    };

    enum class TextSize {
        Default = 0,
        Regular,
        SuperRegular,
        Title,
        SuperTitle,
    };

    enum class Transition {
        None = 0,
        PopInPopOut,
    };

    enum class WindowMode {
        Card = 0,
        Panel,
    };

    enum class Align {
        Start = 0,
        Center,
        End,
        Stretch,
    };

    enum class StyleVar {
        WindowRounding = 0,
        PopupRounding,
        ScrollbarSize,
    };

    enum class TrafficLightAction : int {
        None = 0,
        Close = 1 << 0,
        Minimize = 1 << 1,
        Maximize = 1 << 2,
    };

    inline TrafficLightAction operator|(TrafficLightAction a, TrafficLightAction b) {
        return static_cast<TrafficLightAction>(static_cast<int>(a) | static_cast<int>(b));
    }

    inline TrafficLightAction& operator|=(TrafficLightAction& a, TrafficLightAction b) {
        a = a | b;
        return a;
    }

    inline bool has_action(TrafficLightAction value, TrafficLightAction flag) {
        return (static_cast<int>(value) & static_cast<int>(flag)) != 0;
    }

    inline ColorSlot profile_to_color_slot(Profile profile) {
        switch (profile) {
        case Profile::TextDisabled:    return ColorSlot::TextDisabled;
        case Profile::Primary:         return ColorSlot::Primary;
        case Profile::DisabledPrimary: return ColorSlot::DisabledPrimary;
        case Profile::Error:           return ColorSlot::Error;
        case Profile::Success:         return ColorSlot::Success;
        case Profile::Warning:         return ColorSlot::Warning;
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

    // ------------------------------------------------------------------
    // Runtime UI context & immediate-mode helpers
    // ------------------------------------------------------------------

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

    inline bool is_input_blocked() {
        return g_ctx.popup_active_last_frame && !g_ctx.bypass_popup_block;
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
        g_ctx.input_order.clear();
        g_ctx.deferred_overlays.clear();
    }

    inline void end_frame() {
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            g_ctx.active_item_id = 0;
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
        if (maximized || drag_bounds.width <= 0.0f || drag_bounds.height <= 0.0f) return;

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

    inline std::vector<std::string> wrap_text_lines(const detail::UiFont& font, const char* text, float font_size, float max_w) {
        std::vector<std::string> lines;
        if (!text) {
            lines.emplace_back();
            return lines;
        }
        std::string current_line;
        const char* p = text;

        while (*p) {
            if (*p == '\n') {
                lines.push_back(current_line);
                current_line.clear();
                ++p;
                continue;
            }
            const char* word_start = p;
            while (*p && *p != ' ' && *p != '\n') ++p;
            std::string word(word_start, static_cast<size_t>(p - word_start));
            if (*p == ' ') ++p;

            std::string candidate = current_line.empty() ? word : (current_line + " " + word);
            if (!current_line.empty() && detail::measure_ui_text(font, candidate.c_str(), font_size).x > max_w) {
                lines.push_back(current_line);
                current_line = std::move(word);
            }
            else {
                current_line = std::move(candidate);
            }
        }
        if (!current_line.empty() || lines.empty()) lines.push_back(std::move(current_line));
        return lines;
    }

    // ------------------------------------------------------------------
    // Scene transition controller
    // ------------------------------------------------------------------

    struct SceneTransition {
        enum class Phase {
            Idle = 0,
            PoppingOut,
            PoppingIn,
        };

        void show(const std::string& start_scene) {
            scene = start_scene;
            phase = Phase::PoppingIn;
            progress = 0.0f;
            t = 0.0f;
            skip_frames = 1;
        }

        void switch_to(const std::string& new_scene, Transition mode) {
            if (scene == new_scene) return;
            if (mode == Transition::None) {
                scene = new_scene;
                pending.clear();
                phase = Phase::Idle;
                progress = 1.0f;
                t = 1.0f;
                skip_frames = 0;
                just_swapped = true;
                return;
            }
            if (phase != Phase::Idle) return;
            pending = new_scene;
            phase = Phase::PoppingOut;
            progress = 0.0f;
        }

        void update(float dt, Transition mode, float out_duration = 0.16f, float in_duration = 0.22f) {
            if (mode == Transition::None) {
                t = 1.0f;
                phase = Phase::Idle;
                return;
            }
            if (skip_frames > 0) {
                --skip_frames;
                return;
            }
            const float safe_dt = std::clamp(dt, 0.0f, 1.0f / 30.0f);

            if (phase == Phase::PoppingOut) {
                progress = std::min(1.0f, progress + safe_dt / std::max(0.01f, out_duration));
                t = 1.0f - (progress * progress);

                if (progress >= 1.0f) {
                    t = 0.0f;
                    progress = 0.0f;
                    scene = pending;
                    pending.clear();
                    just_swapped = true;
                    skip_frames = 1;
                    phase = Phase::PoppingIn;
                }
            }
            else if (phase == Phase::PoppingIn) {
                progress = std::min(1.0f, progress + safe_dt / std::max(0.01f, in_duration));
                const float inv = 1.0f - progress;
                t = 1.0f - inv * inv * inv;

                if (progress >= 1.0f) {
                    t = 1.0f;
                    phase = Phase::Idle;
                }
            }
        }

        bool consume_just_swapped() {
            const bool v = just_swapped;
            just_swapped = false;
            return v;
        }

        const std::string& current() const { return scene; }
        float alpha() const { return std::clamp(t, 0.0f, 1.0f); }
        float content_alpha() const { return std::clamp((t - 0.15f) / 0.85f, 0.0f, 1.0f); }
        float scale() const { return 0.86f + 0.14f * std::clamp(t, 0.0f, 1.0f); }
        bool is_animating() const { return phase != Phase::Idle; }

    private:
        std::string scene;
        std::string pending;
        Phase phase = Phase::Idle;
        float progress = 0.0f;
        float t = 1.0f;
        int skip_frames = 0;
        bool just_swapped = false;
    };

    // ------------------------------------------------------------------
    // Core component interface & hybrid ownership handle
    // ------------------------------------------------------------------

    struct LayoutSize {
        float width = 0.0f;
        float height = 0.0f;
    };

    struct Component {
        widget_id_t id = next_widget_id();

        Component() = default;
        Component(const Component&) : id(next_widget_id()) {}
        Component& operator=(const Component&) { return *this; }
        Component(Component&& other) noexcept : id(other.id) {}
        Component& operator=(Component&& other) noexcept {
            if (this != &other) id = other.id;
            return *this;
        }
        virtual ~Component() = default;

        virtual LayoutSize measure(float available_w, float available_h) = 0;
        virtual void render(Rectangle bounds) = 0;
        virtual bool expands_x() const { return false; }
        virtual bool expands_y() const { return false; }
    };

    struct Child {
        Component* ptr = nullptr;
        std::unique_ptr<Component> owned;

        Child() = default;
        explicit Child(Component* non_owning) : ptr(non_owning) {}
        explicit Child(std::unique_ptr<Component> own) : ptr(own.get()), owned(std::move(own)) {}

        Child(const Child&) = delete;
        Child& operator=(const Child&) = delete;
        Child(Child&&) noexcept = default;
        Child& operator=(Child&&) noexcept = default;

        Component* get() const { return ptr; }
        Component* operator->() const { return ptr; }
        Component& operator*() const { return *ptr; }
        explicit operator bool() const { return ptr != nullptr; }
    };

    template <typename T>
    Child make_child(T&& item) {
        using BaseT = std::remove_cvref_t<T>;
        static_assert(std::is_base_of_v<Component, BaseT>, "Child must derive from qui::Component");
        if constexpr (std::is_lvalue_reference_v<T>) {
            return Child(&item);
        }
        else {
            return Child(std::make_unique<BaseT>(std::forward<T>(item)));
        }
    }

    // ------------------------------------------------------------------
    // Layout containers
    // ------------------------------------------------------------------

    struct Spacer : Component {
        float width = 0.0f;
        float height = 0.0f;
        bool flex_x = false;
        bool flex_y = false;

        Spacer() = default;
        Spacer(float width, float height, bool flex_x = false, bool flex_y = false)
            : width(width), height(height), flex_x(flex_x), flex_y(flex_y) {
        }

        static Spacer flex() { return Spacer(0.0f, 0.0f, true, true); }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            return { width * s, height * s };
        }

        void render(Rectangle /*bounds*/) override {}
        bool expands_x() const override { return flex_x; }
        bool expands_y() const override { return flex_y; }
    };

    struct ListOptions {
        float padding = 0.0f;
        float gap = 12.0f;
        Align align = Align::Start;
        bool expand_x = false;
        bool expand_y = false;
    };

    struct VerticalList : Component {
        ListOptions options;
        std::vector<Child> children;

        template <typename... Children>
            requires (std::is_base_of_v<Component, std::remove_cvref_t<Children>> && ...)
        explicit VerticalList(ListOptions opts = {}, Children&&... kids)
            : options(std::move(opts)) {
            add_all(std::forward<Children>(kids)...);
        }

        template <typename First, typename... Rest>
            requires std::is_base_of_v<Component, std::remove_cvref_t<First>> &&
        (std::is_base_of_v<Component, std::remove_cvref_t<Rest>> && ...)
            explicit VerticalList(First&& first, Rest&&... rest) {
            add_all(std::forward<First>(first), std::forward<Rest>(rest)...);
        }

        template <typename T>
        void add(T&& kid) {
            children.push_back(make_child(std::forward<T>(kid)));
        }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float gap = options.gap * s;
            const float inner_w = std::max(0.0f, available_w - pad * 2.0f);
            const float inner_h = std::max(0.0f, available_h - pad * 2.0f);

            float max_w = 0.0f;
            float total_h = 0.0f;
            size_t count = 0;

            for (const auto& child : children) {
                if (!child) continue;
                const LayoutSize sz = child->measure(inner_w, inner_h);
                max_w = std::max(max_w, sz.width);
                total_h += sz.height;
                ++count;
            }
            if (count > 1) total_h += gap * static_cast<float>(count - 1);

            return { max_w + pad * 2.0f, total_h + pad * 2.0f };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float gap = options.gap * s;
            const float inner_x = bounds.x + pad;
            const float inner_y = bounds.y + pad;
            const float inner_w = std::max(0.0f, bounds.width - pad * 2.0f);
            const float inner_h = std::max(0.0f, bounds.height - pad * 2.0f);

            std::vector<LayoutSize> sizes;
            sizes.reserve(children.size());

            float fixed_h = 0.0f;
            size_t count = 0;
            size_t flex_count = 0;

            for (const auto& child : children) {
                if (!child) {
                    sizes.push_back({});
                    continue;
                }
                const LayoutSize sz = child->measure(inner_w, inner_h);
                sizes.push_back(sz);
                ++count;
                if (child->expands_y()) ++flex_count;
                else fixed_h += sz.height;
            }
            if (count > 1) fixed_h += gap * static_cast<float>(count - 1);
            const float flex_h = (flex_count > 0) ? (std::max(0.0f, inner_h - fixed_h) / static_cast<float>(flex_count)) : 0.0f;

            float y = inner_y;
            for (size_t i = 0; i < children.size(); ++i) {
                if (!children[i]) continue;
                const float ch = children[i]->expands_y() ? flex_h : sizes[i].height;
                const float cw = (children[i]->expands_x() || options.align == Align::Stretch)
                    ? inner_w
                    : std::min(inner_w, sizes[i].width);

                float cx = inner_x;
                if (options.align == Align::Center) cx = inner_x + (inner_w - cw) * 0.5f;
                else if (options.align == Align::End) cx = inner_x + (inner_w - cw);

                children[i]->render({ cx, y, cw, ch });
                y += ch + gap;
            }
        }

    private:
        template <typename... Children>
        void add_all(Children&&... kids) {
            children.reserve(sizeof...(kids));
            (children.push_back(make_child(std::forward<Children>(kids))), ...);
        }
    };

    struct HorizontalList : Component {
        ListOptions options{ .padding = 0.0f, .gap = 10.0f, .align = Align::Center };
        std::vector<Child> children;

        template <typename... Children>
            requires (std::is_base_of_v<Component, std::remove_cvref_t<Children>> && ...)
        explicit HorizontalList(ListOptions opts = { .padding = 0.0f, .gap = 10.0f, .align = Align::Center }, Children&&... kids)
            : options(std::move(opts)) {
            add_all(std::forward<Children>(kids)...);
        }

        template <typename First, typename... Rest>
            requires std::is_base_of_v<Component, std::remove_cvref_t<First>> &&
        (std::is_base_of_v<Component, std::remove_cvref_t<Rest>> && ...)
            explicit HorizontalList(First&& first, Rest&&... rest) {
            add_all(std::forward<First>(first), std::forward<Rest>(rest)...);
        }

        template <typename T>
        void add(T&& kid) {
            children.push_back(make_child(std::forward<T>(kid)));
        }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float gap = options.gap * s;
            const float inner_w = std::max(0.0f, available_w - pad * 2.0f);
            const float inner_h = std::max(0.0f, available_h - pad * 2.0f);

            float total_w = 0.0f;
            float max_h = 0.0f;
            size_t count = 0;

            for (const auto& child : children) {
                if (!child) continue;
                const LayoutSize sz = child->measure(inner_w, inner_h);
                total_w += sz.width;
                max_h = std::max(max_h, sz.height);
                ++count;
            }
            if (count > 1) total_w += gap * static_cast<float>(count - 1);

            return { total_w + pad * 2.0f, max_h + pad * 2.0f };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float gap = options.gap * s;
            const float inner_x = bounds.x + pad;
            const float inner_y = bounds.y + pad;
            const float inner_w = std::max(0.0f, bounds.width - pad * 2.0f);
            const float inner_h = std::max(0.0f, bounds.height - pad * 2.0f);

            std::vector<LayoutSize> sizes;
            sizes.reserve(children.size());

            float fixed_w = 0.0f;
            size_t count = 0;
            size_t flex_count = 0;

            for (const auto& child : children) {
                if (!child) {
                    sizes.push_back({});
                    continue;
                }
                const LayoutSize sz = child->measure(inner_w, inner_h);
                sizes.push_back(sz);
                ++count;
                if (child->expands_x()) ++flex_count;
                else fixed_w += sz.width;
            }
            if (count > 1) fixed_w += gap * static_cast<float>(count - 1);
            const float flex_w = (flex_count > 0) ? (std::max(0.0f, inner_w - fixed_w) / static_cast<float>(flex_count)) : 0.0f;

            float x = inner_x;
            for (size_t i = 0; i < children.size(); ++i) {
                if (!children[i]) continue;
                const float cw = children[i]->expands_x() ? flex_w : sizes[i].width;
                const float ch = (children[i]->expands_y() || options.align == Align::Stretch)
                    ? inner_h
                    : std::min(inner_h, sizes[i].height);

                float cy = inner_y;
                if (options.align == Align::Center) cy = inner_y + (inner_h - ch) * 0.5f;
                else if (options.align == Align::End) cy = inner_y + (inner_h - ch);

                children[i]->render({ x, cy, cw, ch });
                x += cw + gap;
            }
        }

    private:
        template <typename... Children>
        void add_all(Children&&... kids) {
            children.reserve(sizeof...(kids));
            (children.push_back(make_child(std::forward<Children>(kids))), ...);
        }
    };

    // ------------------------------------------------------------------
    // Basic components
    // ------------------------------------------------------------------

    struct TextOptions {
        Profile profile = Profile::Text;
        TextSize size = TextSize::Default;
        bool bold = false;
        bool wrap = false;
        bool expand_x = false;
    };

    struct Text : Component {
        std::string content;
        TextOptions options;

        explicit Text(std::string text = "", TextOptions opts = {})
            : content(std::move(text)), options(std::move(opts)) {
        }

        bool expands_x() const override { return options.wrap || options.expand_x; }

        LayoutSize measure_styled(float available_w, float /*available_h*/,
            TextSize default_size = TextSize::Regular, bool default_bold = false, float scale = 1.0f) const {
            const detail::UiFont* f = resolve_font(default_size, default_bold);
            if (!f) return { 0.0f, 0.0f };
            const float font_size = f->pt_size * scale;

            if (!options.wrap) {
                const Vector2 sz = detail::measure_ui_text(*f, content.c_str(), font_size);
                return { sz.x, sz.y };
            }

            const float max_w = std::max(10.0f, available_w);
            const auto lines = wrap_text_lines(*f, content.c_str(), font_size, max_w);
            const float line_h = font_size * 1.25f;
            float widest = 0.0f;
            for (const auto& line : lines) {
                widest = std::max(widest, detail::measure_ui_text(*f, line.c_str(), font_size).x);
            }
            return { std::min(max_w, widest), static_cast<float>(lines.size()) * line_h };
        }

        void render_styled(Rectangle bounds, const Rgba* color_override = nullptr,
            float alpha_mul = 1.0f, TextSize default_size = TextSize::Regular,
            bool default_bold = false, float scale = 1.0f) const {
            const detail::UiFont* f = resolve_font(default_size, default_bold);
            if (!f) return;
            const float font_size = f->pt_size * scale;
            const Rgba base_col = color_override ? *color_override : g_style.color(profile_to_color_slot(options.profile));
            const Color col = apply_content_alpha(base_col.with_alpha(alpha_mul).to_color());

            if (!options.wrap) {
                detail::draw_ui_text(*f, content.c_str(), { bounds.x, bounds.y }, font_size, col);
                return;
            }

            const float max_w = std::max(10.0f, bounds.width);
            const auto lines = wrap_text_lines(*f, content.c_str(), font_size, max_w);
            const float line_h = font_size * 1.25f;
            for (size_t i = 0; i < lines.size(); ++i) {
                detail::draw_ui_text(*f, lines[i].c_str(), { bounds.x, bounds.y + static_cast<float>(i) * line_h }, font_size, col);
            }
        }

        LayoutSize measure(float available_w, float available_h) override {
            return measure_styled(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            render_styled(bounds);
        }

    protected:
        const detail::UiFont* resolve_font(TextSize default_size = TextSize::Regular, bool default_bold = false) const {
            return g_ctx.fonts.resolve(options.size, options.bold || default_bold, default_size);
        }
    };

    struct BoldText : Text {
        explicit BoldText(std::string text = "", TextOptions opts = {})
            : Text(std::move(text), make_bold_opts(std::move(opts))) {
        }

    private:
        static TextOptions make_bold_opts(TextOptions opts) {
            opts.bold = true;
            if (opts.size == TextSize::Default) opts.size = TextSize::Title;
            return opts;
        }
    };

    struct FpsText : Text {
        std::string prefix;
        std::string suffix;

        explicit FpsText(TextOptions opts = {}, std::string prefix = "", std::string suffix = " FPS")
            : Text(prefix + "0" + suffix, std::move(opts)),
            prefix(std::move(prefix)),
            suffix(std::move(suffix)) {
        }

        LayoutSize measure(float available_w, float available_h) override {
            update_text();
            return Text::measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            update_text();
            Text::render(bounds);
        }

    private:
        void update_text() {
            content = prefix + std::to_string(GetFPS()) + suffix;
        }
    };

    struct IconOptions {
        Profile profile = Profile::Text;
        TextSize size = TextSize::Default;
        float custom_size = 0.0f;
    };

    inline float resolve_icon_pt_size(TextSize size, TextSize default_size = TextSize::Regular, float custom_size = 0.0f) {
        if (custom_size > 0.0f) return custom_size * g_ctx.dpi_scale;
        if (const detail::UiFont* f = g_ctx.fonts.resolve(size, false, default_size)) return f->pt_size;
        return g_ctx.default_font_size;
    }

    struct Icon : Component {
        icon_codepoint_t codepoint = 0;
        IconOptions options;

        Icon() = default;

        template <IconCode T>
        explicit Icon(T icon, IconOptions opts = {})
            : codepoint(to_icon_codepoint(icon)), options(std::move(opts)) {
        }

        LayoutSize measure_styled(TextSize default_size = TextSize::Regular, float scale = 1.0f) const {
            const float pt_size = resolve_icon_pt_size(options.size, default_size, options.custom_size);
            const Vector2 sz = detail::measure_icon_glyph(codepoint, pt_size, g_ctx.icon_font_weight, scale);
            return { sz.x, sz.y };
        }

        void render_styled(Rectangle bounds, const Rgba* color_override = nullptr,
            float alpha_mul = 1.0f, TextSize default_size = TextSize::Regular, float scale = 1.0f) const {
            const float pt_size = resolve_icon_pt_size(options.size, default_size, options.custom_size);
            const Vector2 sz = detail::measure_icon_glyph(codepoint, pt_size, g_ctx.icon_font_weight, scale);
            const Rgba base_col = color_override ? *color_override : g_style.color(profile_to_color_slot(options.profile));
            const Color col = apply_content_alpha(base_col.with_alpha(alpha_mul).to_color());
            const float y = bounds.y + (bounds.height - sz.y) * 0.5f;
            detail::draw_icon_glyph(codepoint, { bounds.x, y }, pt_size, col, g_ctx.icon_font_weight, scale);
        }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            return measure_styled();
        }

        void render(Rectangle bounds) override {
            render_styled(bounds);
        }
    };

    struct IconedText : Component {
        icon_codepoint_t icon = 0;
        std::string content;
        TextOptions options;
        float gap = 8.0f;

        IconedText() = default;

        template <IconCode T>
        IconedText(T icon_code, std::string text, TextOptions opts = {}, float icon_gap = 8.0f)
            : icon(to_icon_codepoint(icon_code)), content(std::move(text)), options(std::move(opts)), gap(icon_gap) {
        }

        bool expands_x() const override { return options.wrap || options.expand_x; }

        LayoutSize measure_styled(float available_w, float /*available_h*/,
            TextSize default_size = TextSize::Regular, bool default_bold = false, float scale = 1.0f) const {
            const detail::UiFont* f = g_ctx.fonts.resolve(options.size, options.bold || default_bold, default_size);
            const float base_pt = f ? f->pt_size : g_ctx.default_font_size;
            const float font_size = base_pt * scale;
            const Vector2 icon_sz = detail::measure_icon_glyph(icon, base_pt, g_ctx.icon_font_weight, scale);

            if (content.empty()) return { icon_sz.x, icon_sz.y };

            const float scaled_gap = gap * g_ctx.dpi_scale * scale;
            if (!f) return { icon_sz.x, icon_sz.y };

            if (!options.wrap) {
                const Vector2 text_sz = detail::measure_ui_text(*f, content.c_str(), font_size);
                return { icon_sz.x + scaled_gap + text_sz.x, std::max(icon_sz.y, text_sz.y) };
            }

            const float text_max_w = std::max(10.0f, available_w - icon_sz.x - scaled_gap);
            const auto lines = wrap_text_lines(*f, content.c_str(), font_size, text_max_w);
            const float line_h = font_size * 1.25f;
            float widest = 0.0f;
            for (const auto& line : lines) {
                widest = std::max(widest, detail::measure_ui_text(*f, line.c_str(), font_size).x);
            }
            const float total_h = std::max(icon_sz.y, static_cast<float>(lines.size()) * line_h);
            return { icon_sz.x + scaled_gap + std::min(text_max_w, widest), total_h };
        }

        void render_styled(Rectangle bounds, const Rgba* color_override = nullptr,
            float alpha_mul = 1.0f, TextSize default_size = TextSize::Regular,
            bool default_bold = false, float scale = 1.0f) const {
            const detail::UiFont* f = g_ctx.fonts.resolve(options.size, options.bold || default_bold, default_size);
            const float base_pt = f ? f->pt_size : g_ctx.default_font_size;
            const float font_size = base_pt * scale;
            const Vector2 icon_sz = detail::measure_icon_glyph(icon, base_pt, g_ctx.icon_font_weight, scale);
            const Rgba base_col = color_override ? *color_override : g_style.color(profile_to_color_slot(options.profile));
            const Color col = apply_content_alpha(base_col.with_alpha(alpha_mul).to_color());

            if (content.empty() || !f) {
                const float icon_y = bounds.y + (bounds.height - icon_sz.y) * 0.5f;
                detail::draw_icon_glyph(icon, { bounds.x, icon_y }, base_pt, col, g_ctx.icon_font_weight, scale);
                return;
            }

            const float scaled_gap = gap * g_ctx.dpi_scale * scale;
            const float text_x = bounds.x + icon_sz.x + scaled_gap;

            if (!options.wrap) {
                const Vector2 text_sz = detail::measure_ui_text(*f, content.c_str(), font_size);
                const float icon_y = bounds.y + (bounds.height - icon_sz.y) * 0.5f;
                const float text_y = bounds.y + (bounds.height - text_sz.y) * 0.5f;
                detail::draw_icon_glyph(icon, { bounds.x, icon_y }, base_pt, col, g_ctx.icon_font_weight, scale);
                detail::draw_ui_text(*f, content.c_str(), { text_x, text_y }, font_size, col);
                return;
            }

            const float icon_y = bounds.y + (font_size - icon_sz.y) * 0.5f;
            detail::draw_icon_glyph(icon, { bounds.x, icon_y }, base_pt, col, g_ctx.icon_font_weight, scale);

            const float text_max_w = std::max(10.0f, bounds.width - icon_sz.x - scaled_gap);
            const auto lines = wrap_text_lines(*f, content.c_str(), font_size, text_max_w);
            const float line_h = font_size * 1.25f;
            for (size_t i = 0; i < lines.size(); ++i) {
                detail::draw_ui_text(*f, lines[i].c_str(), { text_x, bounds.y + static_cast<float>(i) * line_h }, font_size, col);
            }
        }

        LayoutSize measure(float available_w, float available_h) override {
            return measure_styled(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            render_styled(bounds);
        }
    };

    using label_variant_t = std::variant<Text, IconedText, Icon>;

    struct Label {
        label_variant_t value;

        Label() : value(Text()) {}
        Label(const char* text) : value(Text(text ? text : "")) {}
        Label(std::string text) : value(Text(std::move(text))) {}
        Label(Text text) : value(std::move(text)) {}
        Label(IconedText icon_text) : value(std::move(icon_text)) {}
        Label(Icon icon) : value(std::move(icon)) {}

        const std::string& text() const {
            static const std::string empty;
            if (const auto* t = std::get_if<Text>(&value)) return t->content;
            if (const auto* it = std::get_if<IconedText>(&value)) return it->content;
            return empty;
        }

        bool has_default_profile() const {
            return std::visit([](const auto& item) {
                return item.options.profile == Profile::Text;
                }, value);
        }

        LayoutSize measure(float available_w = FLT_MAX, float available_h = FLT_MAX,
            TextSize default_size = TextSize::Regular, bool default_bold = false, float scale = 1.0f) const {
            return std::visit([&](const auto& item) -> LayoutSize {
                using ItemT = std::decay_t<decltype(item)>;
                if constexpr (std::is_same_v<ItemT, Icon>) {
                    return item.measure_styled(default_size, scale);
                }
                else {
                    return item.measure_styled(available_w, available_h, default_size, default_bold, scale);
                }
                }, value);
        }

        void render(Rectangle bounds, const Rgba* color_override = nullptr,
            float alpha_mul = 1.0f, TextSize default_size = TextSize::Regular,
            bool default_bold = false, float scale = 1.0f) const {
            std::visit([&](const auto& item) {
                using ItemT = std::decay_t<decltype(item)>;
                if constexpr (std::is_same_v<ItemT, Icon>) {
                    item.render_styled(bounds, color_override, alpha_mul, default_size, scale);
                }
                else {
                    item.render_styled(bounds, color_override, alpha_mul, default_size, default_bold, scale);
                }
                }, value);
        }
    };

    struct CircleButton : Component {
        Rgba color = { 200, 200, 200, 100 };
        float radius = 6.0f;
        callback_t on_click;

        CircleButton() = default;
        CircleButton(Rgba color, float radius = 6.0f, callback_t on_click = {})
            : color(color), radius(radius), on_click(std::move(on_click)) {
        }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            const float d = radius * g_ctx.dpi_scale * 2.0f;
            return { d, d };
        }

        void render(Rectangle bounds) override {
            const float r = radius * g_ctx.dpi_scale;
            const Vector2 center = { bounds.x + r, bounds.y + r };
            const Vector2 mouse = GetMousePosition();
            const float dx = mouse.x - center.x;
            const float dy = mouse.y - center.y;
            const bool hit_test = detail::is_point_in_scissor(mouse) &&
                (dx * dx + dy * dy <= (r + 2.0f) * (r + 2.0f));

            bool hovered = false;
            bool held = false;
            const bool clicked = item_behavior(id, hit_test, &hovered, &held);

            Rgba draw_col = color;
            draw_col.a = (hovered || held) ? 180 : 100;

            detail::draw_sdf_rect({ bounds.x - 1.0f, bounds.y, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f },
                r + 1.0f, BLANK, 2.0f, apply_content_alpha(Color{ 200, 200, 200, 60 }));
            detail::draw_sdf_rect({ bounds.x, bounds.y, r * 2.0f, r * 2.0f },
                r, apply_content_alpha(draw_col.to_color()),
                1.5f, apply_content_alpha(Color{ 255, 255, 255, 40 }));

            if (clicked && on_click) on_click();
        }
    };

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

    struct ButtonOptions {
        float width = 0.0f;
        float height = 0.0f;
        bool expand_x = false;
        Profile profile = Profile::Primary;
        bool disabled = false;
        callback_t on_click;
    };

    struct Button : Component {
        Label label;
        ButtonOptions options;
        callback_t on_click;
        float hover_anim = 0.0f;

        explicit Button(Label label = "", ButtonOptions opts = {})
            : label(std::move(label)), options(std::move(opts)) {
            on_click = std::move(options.on_click);
            options.on_click = {};
        }

        bool expands_x() const override { return options.expand_x && options.width <= 0.0f; }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            float font_size = 16.0f;
            current_font(&font_size);
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
            const float w = (options.width > 0.0f) ? (options.width * s) : (lbl_sz.width + g_style.frame_padding.x * 2.0f);
            const float h = (options.height > 0.0f) ? (options.height * s) : (std::max(font_size, lbl_sz.height) + g_style.frame_padding.y * 2.0f);
            return { w, h };
        }

        void render(Rectangle bounds) override {
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);

            bool hovered = false;
            bool active = false;
            const bool clicked = !options.disabled && item_behavior(id, is_rect_hovered(bounds), &hovered, &active);

            const float target = (!options.disabled && hovered) ? 1.0f : 0.0f;
            hover_anim += (target - hover_anim) * std::clamp(std::min(GetFrameTime(), 0.05f) * 12.0f, 0.0f, 1.0f);
            if (hover_anim < 0.001f) hover_anim = 0.0f;
            if (hover_anim > 0.999f) hover_anim = 1.0f;

            const Vector2 center = { bounds.x + bounds.width * 0.5f, bounds.y + bounds.height * 0.5f };
            const float scale = options.disabled ? 1.0f : (1.0f - (0.03f * hover_anim + (active ? 0.01f : 0.0f)));
            const Rectangle box = {
                center.x - bounds.width * 0.5f * scale,
                center.y - bounds.height * 0.5f * scale,
                bounds.width * scale,
                bounds.height * scale
            };

            Rgba col;
            if (options.disabled) {
                col = g_style.color(ColorSlot::ButtonDisabled);
            }
            else if (options.profile == Profile::Error) {
                col = active
                    ? g_style.color(ColorSlot::ErrorActive)
                    : Rgba::lerp(g_style.color(ColorSlot::Error), g_style.color(ColorSlot::ErrorHovered), hover_anim);
            }
            else {
                col = active
                    ? g_style.color(ColorSlot::ButtonActive)
                    : Rgba::lerp(g_style.color(ColorSlot::Button), g_style.color(ColorSlot::ButtonHovered), hover_anim);
            }

            detail::draw_sdf_rect(box, g_style.frame_rounding * scale, apply_content_alpha(col.to_color()),
                g_style.frame_border_size, apply_content_alpha(g_style.color(ColorSlot::Border).to_color()));

            const Rectangle lbl_rect = {
                center.x - lbl_sz.width * 0.5f,
                center.y - lbl_sz.height * 0.5f,
                lbl_sz.width,
                lbl_sz.height
            };
            const Rgba disabled_col = g_style.color(ColorSlot::TextDisabled);
            label.render(lbl_rect, options.disabled ? &disabled_col : nullptr);

            if (clicked && on_click) on_click();
        }
    };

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
            g_ctx.input_order.push_back(id);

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
            mark_item_interaction(hovered, focused || dragging || g_ctx.active_item_id == id);

            int len = static_cast<int>(content.size());
            cursor = std::clamp(cursor, 0, len);
            sel_anchor = std::clamp(sel_anchor, 0, len);

            auto prev_char_pos = [&](int pos) -> int {
                if (pos <= 0) return 0;
                int p = pos - 1;
                while (p > 0 && ((static_cast<uint8_t>(content[static_cast<size_t>(p)]) & 0xC0) == 0x80)) --p;
                return p;
                };
            auto next_char_pos = [&](int pos) -> int {
                if (pos >= len) return len;
                int p = pos + 1;
                while (p < len && ((static_cast<uint8_t>(content[static_cast<size_t>(p)]) & 0xC0) == 0x80)) ++p;
                return p;
                };
            auto is_space_at = [&](int pos) -> bool {
                if (pos < 0 || pos >= len) return false;
                const unsigned char ch = static_cast<unsigned char>(content[static_cast<size_t>(pos)]);
                return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
                };
            auto is_word_char_at = [&](int pos) -> bool {
                if (pos < 0 || pos >= len) return false;
                const unsigned char ch = static_cast<unsigned char>(content[static_cast<size_t>(pos)]);
                if (ch >= 0x80) return true;
                return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                    (ch >= '0' && ch <= '9') || ch == '_';
                };
            auto prev_word_pos = [&](int pos) -> int {
                int p = pos;
                while (p > 0 && is_space_at(prev_char_pos(p))) p = prev_char_pos(p);
                if (p <= 0) return 0;
                const int q = prev_char_pos(p);
                if (is_word_char_at(q)) {
                    while (p > 0 && is_word_char_at(prev_char_pos(p))) p = prev_char_pos(p);
                }
                else {
                    while (p > 0) {
                        const int prev = prev_char_pos(p);
                        if (is_space_at(prev) || is_word_char_at(prev)) break;
                        p = prev;
                    }
                }
                return p;
                };
            auto next_word_pos = [&](int pos) -> int {
                int p = pos;
                while (p < len && is_space_at(p)) p = next_char_pos(p);
                if (p >= len) return len;
                if (is_word_char_at(p)) {
                    while (p < len && is_word_char_at(p)) p = next_char_pos(p);
                }
                else {
                    while (p < len && !is_space_at(p) && !is_word_char_at(p)) p = next_char_pos(p);
                }
                return p;
                };

            std::string display_str;
            std::vector<int> byte_to_disp(static_cast<size_t>(len) + 1, 0);
            auto rebuild_display = [&]() {
                display_str.clear();
                byte_to_disp.assign(static_cast<size_t>(len) + 1, 0);
                if (options.hide_content) {
                    int p = 0;
                    while (p < len) {
                        byte_to_disp[static_cast<size_t>(p)] = static_cast<int>(display_str.size());
                        display_str += "\xE2\x80\xA2";
                        const int nxt = next_char_pos(p);
                        for (int k = p + 1; k < nxt; ++k) {
                            byte_to_disp[static_cast<size_t>(k)] = byte_to_disp[static_cast<size_t>(p)];
                        }
                        p = nxt;
                    }
                    byte_to_disp[static_cast<size_t>(len)] = static_cast<int>(display_str.size());
                }
                else {
                    display_str = content;
                    for (int k = 0; k <= len; ++k) byte_to_disp[static_cast<size_t>(k)] = k;
                }
                };
            rebuild_display();

            auto measure_display_prefix = [&](int byte_idx) -> float {
                if (!f || byte_idx <= 0) return 0.0f;
                const int disp_idx = byte_to_disp[static_cast<size_t>(std::clamp(byte_idx, 0, len))];
                const std::string sub = display_str.substr(0, static_cast<size_t>(disp_idx));
                return detail::measure_ui_text(*f, sub.c_str(), font_size).x;
                };

            auto byte_from_local_x = [&](float target_x) -> int {
                int best_byte = 0;
                float best_dist = fabsf(target_x);
                int p = 0;
                while (p <= len) {
                    const float px = measure_display_prefix(p);
                    const float d = fabsf(px - target_x);
                    if (d <= best_dist) {
                        best_dist = d;
                        best_byte = p;
                    }
                    if (p == len) break;
                    p = next_char_pos(p);
                }
                return best_byte;
                };

            const float pad_x = g_style.frame_padding.x;
            const float text_area_w = std::max(10.0f, bounds.width - pad_x * 2.0f);

            if (focused && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || (dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT)))) {
                const float local_x = (GetMousePosition().x - (bounds.x + pad_x)) + scroll_x;
                const int hit = byte_from_local_x(local_x);
                cursor = hit;
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !IsKeyDown(KEY_LEFT_SHIFT) && !IsKeyDown(KEY_RIGHT_SHIFT)) {
                    sel_anchor = hit;
                }
                blink_timer = 0.0f;
            }

            bool submitted = false;
            bool text_changed = false;

            if (focused) {
                auto delete_selection = [&]() -> bool {
                    if (cursor == sel_anchor) return false;
                    const int a = std::min(cursor, sel_anchor);
                    const int b = std::max(cursor, sel_anchor);
                    content.erase(static_cast<size_t>(a), static_cast<size_t>(b - a));
                    len = static_cast<int>(content.size());
                    cursor = sel_anchor = a;
                    text_changed = true;
                    return true;
                    };

                auto insert_bytes = [&](const char* str, int add_len) {
                    delete_selection();
                    int copy_len = add_len;
                    if (options.max_length > 0) {
                        const int avail = std::max(0, static_cast<int>(options.max_length) - len);
                        copy_len = std::min(copy_len, avail);
                    }
                    if (copy_len <= 0) return;
                    content.insert(static_cast<size_t>(cursor), str, static_cast<size_t>(copy_len));
                    len = static_cast<int>(content.size());
                    cursor += copy_len;
                    sel_anchor = cursor;
                    blink_timer = 0.0f;
                    text_changed = true;
                    };

                const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
                const bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
                const bool super = IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
                const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
#ifdef __APPLE__
                const bool cmd_mod = super;
                const bool word_mod = alt;
                (void)ctrl;
#else
                const bool cmd_mod = ctrl;
                const bool word_mod = ctrl;
                (void)super;
#endif

                bool saw_char_7 = false;
                bool saw_char_1 = false;
                int cp = 0;
                while ((cp = GetCharPressed()) > 0) {
                    if (cp == '7') saw_char_7 = true;
                    if (cp == '1') saw_char_1 = true;
                    if (cp >= 32 && !(cmd_mod && !alt)) {
                        int utf8_len = 0;
                        const char* utf8 = CodepointToUTF8(cp, &utf8_len);
                        if (utf8 && utf8_len > 0) insert_bytes(utf8, utf8_len);
                    }
                }

                if (cmd_mod && IsKeyPressed(KEY_A)) {
                    sel_anchor = 0;
                    cursor = len;
                }
                if (cmd_mod && (IsKeyPressed(KEY_C) || IsKeyPressed(KEY_X)) && !options.hide_content && cursor != sel_anchor) {
                    const int a = std::min(cursor, sel_anchor);
                    const int b = std::max(cursor, sel_anchor);
                    const std::string sel = content.substr(static_cast<size_t>(a), static_cast<size_t>(b - a));
                    SetClipboardText(sel.c_str());
                    if (IsKeyPressed(KEY_X)) delete_selection();
                }
                if (cmd_mod && IsKeyPressed(KEY_V)) {
                    const char* clip = GetClipboardText();
                    if (clip) {
                        std::string clean;
                        for (const char* c = clip; *c; ++c) {
                            if (*c != '\r' && *c != '\n') clean.push_back(*c);
                        }
                        insert_bytes(clean.c_str(), static_cast<int>(clean.size()));
                    }
                }

                if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
                    if (!delete_selection() && cursor > 0) {
                        int prev = word_mod ? prev_word_pos(cursor) : prev_char_pos(cursor);
#ifdef __APPLE__
                        if (cmd_mod) prev = 0;
#endif
                        content.erase(static_cast<size_t>(prev), static_cast<size_t>(cursor - prev));
                        len = static_cast<int>(content.size());
                        cursor = sel_anchor = prev;
                        text_changed = true;
                    }
                    blink_timer = 0.0f;
                }
                if (IsKeyPressed(KEY_DELETE) || IsKeyPressedRepeat(KEY_DELETE)) {
                    if (!delete_selection() && cursor < len) {
                        const int nxt = next_char_pos(cursor);
                        content.erase(static_cast<size_t>(cursor), static_cast<size_t>(nxt - cursor));
                        len = static_cast<int>(content.size());
                        text_changed = true;
                    }
                    blink_timer = 0.0f;
                }

                const bool kp7_as_home = (IsKeyPressed(KEY_KP_7) || IsKeyPressedRepeat(KEY_KP_7)) && !saw_char_7 && !detail::is_num_lock_on();
                const bool kp1_as_end = (IsKeyPressed(KEY_KP_1) || IsKeyPressedRepeat(KEY_KP_1)) && !saw_char_1 && !detail::is_num_lock_on();
                bool go_home = IsKeyPressed(KEY_HOME) || IsKeyPressedRepeat(KEY_HOME) || detail::is_home_key_pressed() || kp7_as_home;
                bool go_end = IsKeyPressed(KEY_END) || IsKeyPressedRepeat(KEY_END) || detail::is_end_key_pressed() || kp1_as_end;
#ifdef __APPLE__
                if (cmd_mod && (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT))) go_home = true;
                if (cmd_mod && (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT))) go_end = true;
#endif

                if (!go_home && (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT))) {
                    if (cursor != sel_anchor && !shift && !word_mod) {
                        cursor = std::min(cursor, sel_anchor);
                    }
                    else {
                        cursor = word_mod ? prev_word_pos(cursor) : prev_char_pos(cursor);
                    }
                    if (!shift) sel_anchor = cursor;
                    blink_timer = 0.0f;
                }
                if (!go_end && (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT))) {
                    if (cursor != sel_anchor && !shift && !word_mod) {
                        cursor = std::max(cursor, sel_anchor);
                    }
                    else {
                        cursor = word_mod ? next_word_pos(cursor) : next_char_pos(cursor);
                    }
                    if (!shift) sel_anchor = cursor;
                    blink_timer = 0.0f;
                }

                const bool effective_shift = shift || detail::is_home_end_shift_forced();
                if (go_home) {
                    cursor = 0;
                    if (!effective_shift) sel_anchor = cursor;
                    blink_timer = 0.0f;
                }
                if (go_end) {
                    cursor = len;
                    if (!effective_shift) sel_anchor = cursor;
                    blink_timer = 0.0f;
                }
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                    submitted = true;
                }

                rebuild_display();
            }

            const float cursor_x = measure_display_prefix(cursor);
            if (cursor_x - scroll_x > text_area_w - 2.0f) scroll_x = cursor_x - text_area_w + 2.0f;
            if (cursor_x - scroll_x < 0.0f) scroll_x = cursor_x;
            const float total_w = measure_display_prefix(len);
            scroll_x = std::clamp(scroll_x, 0.0f, std::max(0.0f, total_w - text_area_w + 2.0f));

            const float dt = std::min(GetFrameTime(), 0.05f);
            hover_anim += ((hovered ? 1.0f : 0.0f) - hover_anim) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
            focus_anim += ((focused ? 1.0f : 0.0f) - focus_anim) * std::clamp(dt * 14.0f, 0.0f, 1.0f);
            blink_timer += dt;
            if (blink_timer > 1.06f) blink_timer -= 1.06f;

            Rgba bg = Rgba::lerp(g_style.color(ColorSlot::FrameBg), g_style.color(ColorSlot::FrameBgHovered), hover_anim);
            bg = Rgba::lerp(bg, g_style.color(ColorSlot::FrameBgActive), focus_anim);
            const Rgba border = Rgba::lerp(g_style.color(ColorSlot::Border), g_style.color(ColorSlot::Button), focus_anim * 0.85f);

            detail::draw_sdf_rect(bounds, g_style.frame_rounding, apply_content_alpha(bg.to_color()),
                g_style.frame_border_size, apply_content_alpha(border.to_color()));

            detail::push_scissor({ bounds.x + pad_x, bounds.y, text_area_w, bounds.height });
            const float text_y = bounds.y + (bounds.height - font_size) * 0.5f;

            if (focused && cursor != sel_anchor) {
                const float x0 = bounds.x + pad_x - scroll_x + measure_display_prefix(std::min(cursor, sel_anchor));
                const float x1 = bounds.x + pad_x - scroll_x + measure_display_prefix(std::max(cursor, sel_anchor));
                detail::draw_sdf_rect({ x0, bounds.y + 5.0f, std::max(1.0f, x1 - x0), bounds.height - 10.0f },
                    3.0f, apply_content_alpha(g_style.color(ColorSlot::Button).with_alpha(0.45f).to_color()));
            }

            if (f) {
                if (len == 0 && !options.hint.empty()) {
                    detail::draw_ui_text(*f, options.hint.c_str(), { bounds.x + pad_x, text_y }, font_size,
                        apply_content_alpha(g_style.color(ColorSlot::TextDisabled).to_color()));
                }
                else if (!display_str.empty()) {
                    detail::draw_ui_text(*f, display_str.c_str(), { bounds.x + pad_x - scroll_x, text_y },
                        font_size, apply_content_alpha(g_style.color(ColorSlot::Text).to_color()));
                }
            }

            if (focused && blink_timer < 0.53f) {
                const float cx = bounds.x + pad_x - scroll_x + cursor_x;
                detail::draw_sdf_line({ cx, bounds.y + 6.0f }, { cx, bounds.y + bounds.height - 6.0f },
                    1.5f, apply_content_alpha(g_style.color(ColorSlot::Text).to_color()));
            }
            detail::pop_scissor();

            if (text_changed && on_change) on_change();
            if (submitted && on_submit) on_submit();
        }
    };

    struct LabeledTextBox : TextBox {
        Label label;
        float label_gap = 6.0f;

        explicit LabeledTextBox(Label label = "", TextBoxOptions opts = {})
            : TextBox(std::move(opts)), label(std::move(label)) {
        }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize label_sz = label.measure(available_w, available_h, TextSize::Regular, false);
            const LayoutSize input_sz = TextBox::measure(available_w, available_h);
            return { std::max(label_sz.width, input_sz.width), label_sz.height + label_gap * s + input_sz.height };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize label_sz = label.measure(bounds.width, bounds.height, TextSize::Regular, false);
            label.render({ bounds.x, bounds.y, bounds.width, label_sz.height });

            const float input_y = bounds.y + label_sz.height + label_gap * s;
            const float input_h = std::max(1.0f, bounds.height - (input_y - bounds.y));
            TextBox::render({ bounds.x, input_y, bounds.width, input_h });
        }
    };

    // ------------------------------------------------------------------
    // Display, surface & container components
    // ------------------------------------------------------------------

    struct DividerOptions {
        float thickness = 1.0f;
        float alpha = 0.55f;
        std::optional<Rgba> color;
    };

    struct Divider : Component {
        DividerOptions options;

        explicit Divider(DividerOptions opts = {})
            : options(std::move(opts)) {
        }

        bool expands_x() const override { return true; }

        LayoutSize measure(float available_w, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            return { std::max(0.0f, available_w), std::max(1.0f, options.thickness * s) };
        }

        void render(Rectangle bounds) override {
            if (bounds.width <= 0.5f) return;
            const float s = g_ctx.dpi_scale;
            const float h = std::max(1.0f, options.thickness * s);
            const Rgba base = options.color ? *options.color : g_style.color(ColorSlot::Border);
            detail::draw_sdf_rect(
                { bounds.x, bounds.y + (bounds.height - h) * 0.5f, bounds.width, h },
                h * 0.5f,
                apply_content_alpha(base.with_alpha(options.alpha).to_color())
            );
        }
    };

    struct BadgeOptions {
        Profile profile = Profile::Primary;
        bool dot = true;
        float padding_x = 10.0f;
        float padding_y = 4.0f;
    };

    struct Badge : Component {
        Label label;
        BadgeOptions options;

        explicit Badge(Label label = "", BadgeOptions opts = {})
            : label(std::move(label)), options(std::move(opts)) {
        }

        LayoutSize measure(float /*available_w*/, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, true);
            const float dot_w = options.dot ? (12.0f * s) : 0.0f;
            return {
                dot_w + lbl_sz.width + options.padding_x * 2.0f * s,
                std::max(lbl_sz.height, 8.0f * s) + options.padding_y * 2.0f * s
            };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize lbl_sz = label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, true);
            const float dot_d = 6.0f * s;
            const float dot_gap = 6.0f * s;
            const float pad_x = options.padding_x * s;
            const float pad_y = options.padding_y * s;
            const float w = (options.dot ? (dot_d + dot_gap) : 0.0f) + lbl_sz.width + pad_x * 2.0f;
            const float h = std::max(lbl_sz.height, 8.0f * s) + pad_y * 2.0f;
            const Rectangle pill = { bounds.x, bounds.y + (bounds.height - h) * 0.5f, w, h };

            const Rgba accent = g_style.color(profile_to_color_slot(options.profile));
            const Rgba bg = accent.with_alpha(0.16f);
            const Rgba border = accent.with_alpha(0.42f);
            const Rgba fg = Rgba::lerp(accent, Rgba(255, 255, 255, 255), 0.12f);

            detail::draw_sdf_rect(pill, h * 0.5f, apply_content_alpha(bg.to_color()),
                1.0f * s, apply_content_alpha(border.to_color()));

            float x = pill.x + pad_x;
            if (options.dot) {
                detail::draw_sdf_rect(
                    { x, pill.y + (h - dot_d) * 0.5f, dot_d, dot_d },
                    dot_d * 0.5f,
                    apply_content_alpha(accent.to_color())
                );
                x += dot_d + dot_gap;
            }

            label.render({ x, pill.y + (h - lbl_sz.height) * 0.5f, lbl_sz.width, lbl_sz.height },
                &fg, 1.0f, TextSize::Regular, true);
        }
    };

    struct CardOptions {
        float padding = -1.0f;
        float rounding = -1.0f;
        bool expand_x = false;
        bool expand_y = false;
        bool hover_effect = true;
        float hover_scale = 0.02f; // 0 = disabilitato, < 0 = shrink
        int hover_cursor = MOUSE_CURSOR_DEFAULT;
        std::optional<Profile> accent_profile;
        std::optional<Shadow> shadow;
        callback_t on_click;
        callback_t on_right_click;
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

        // Chiamato ogni frame per gestire sia fade-in che fade-out tramite hover_anim in [0, 1]
        virtual void on_hover() {
            draw_scale = 1.0f + hover_scale * hover_anim;
            draw_bg = Rgba::lerp(draw_bg, g_style.color(ColorSlot::CardBgHovered), hover_anim);
            if (is_hovered && hover_cursor != MOUSE_CURSOR_DEFAULT) {
                g_ctx.requested_cursor = hover_cursor;
            }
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

            const bool child_hovered = !prev_hovered && g_ctx.any_item_hovered;
            const bool child_claimed_l = (g_ctx.active_item_id != prev_active_l) ||
                (g_ctx.active_item_id != 0 && g_ctx.active_item_id != id);
            const bool child_claimed_r = (g_ctx.active_right_item_id != prev_active_r) ||
                (g_ctx.active_right_item_id != 0 && g_ctx.active_right_item_id != id);

            bool l_hov = false, l_held = false;
            const bool l_clicked = item_behavior(id, in_card && !child_hovered && !child_claimed_l, &l_hov, &l_held, MOUSE_BUTTON_LEFT);
            bool r_hov = false, r_held = false;
            const bool r_clicked = item_behavior(id, in_card && !child_hovered && !child_claimed_r, &r_hov, &r_held, MOUSE_BUTTON_RIGHT);

            if (l_clicked) on_click();
            if (r_clicked) on_right_click();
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

    struct ScrollViewOptions {
        float padding = 0.0f;
        float wheel_speed = 48.0f;
        bool expand_x = true;
        bool expand_y = true;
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

            const LayoutSize sz = content ? content->measure(inner_w, FLT_MAX) : LayoutSize{};
            content_h = sz.height;
            const float max_scroll = std::max(0.0f, content_h - view_h);

            if (is_rect_hovered(bounds) && max_scroll > 0.5f) {
                const float wheel = GetMouseWheelMove();
                if (wheel != 0.0f) scroll_y -= wheel * options.wheel_speed * s;
            }
            scroll_y = std::clamp(scroll_y, 0.0f, max_scroll);

            detail::push_scissor(bounds);
            if (content) {
                content->render({ inner_x, inner_y - scroll_y, inner_w, std::max(view_h, content_h) });
            }
            detail::pop_scissor();

            if (max_scroll > 1.0f) {
                const float bar_w = g_style.scrollbar_size;
                const float track_y = bounds.y + 4.0f * s;
                const float track_h = std::max(1.0f, bounds.height - 8.0f * s);
                const float thumb_h = std::max(24.0f * s, track_h * (view_h / std::max(1.0f, content_h)));
                const float thumb_y = track_y + (track_h - thumb_h) * (scroll_y / max_scroll);
                const Rectangle thumb_rect = { bounds.x + bounds.width - bar_w, thumb_y, bar_w, thumb_h };

                const widget_id_t bar_id = hash_id_with_seed("VScrollBar", id);
                const bool bar_allow_hover = (g_ctx.active_item_id == 0 && (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
                    || (g_ctx.active_item_id == bar_id);
                const bool thumb_hovered = bar_allow_hover && is_rect_hovered({ thumb_rect.x - 5.0f * s, thumb_rect.y, thumb_rect.width + 7.0f * s, thumb_rect.height });

                if (thumb_hovered && g_ctx.active_item_id == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    dragging_bar = true;
                    drag_offset = GetMousePosition().y - thumb_y;
                    g_ctx.active_item_id = bar_id;
                }
                if (dragging_bar) {
                    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                        const float new_thumb_y = std::clamp(GetMousePosition().y - drag_offset, track_y, track_y + track_h - thumb_h);
                        scroll_y = ((new_thumb_y - track_y) / std::max(1.0f, track_h - thumb_h)) * max_scroll;
                    }
                    else {
                        dragging_bar = false;
                    }
                }
                mark_item_interaction(thumb_hovered, dragging_bar);

                const Rgba grab_col = dragging_bar
                    ? g_style.color(ColorSlot::ScrollbarGrabActive)
                    : (thumb_hovered ? g_style.color(ColorSlot::ScrollbarGrabHovered) : g_style.color(ColorSlot::ScrollbarGrab));
                detail::draw_sdf_rect(thumb_rect, bar_w * 0.5f, apply_content_alpha(grab_col.to_color()));
            }
        }
    };

    struct GridOptions {
        int columns = 0; // 0 = responsive auto-fit con min_column_width
        float min_column_width = 260.0f;
        float gap_x = 16.0f;
        float gap_y = 16.0f;
        float padding = 0.0f;
        bool expand_x = true;
        bool expand_y = false;
        bool equal_row_height = true;
        // For stable content only. Offscreen rows do not receive render/input calls.
        // Call invalidate_layout() after edits that change item sizes or order.
        bool virtualize_rows = false;
        float overscan = 32.0f; // logical units for shadows and hover effects
    };

    struct Grid : Component {
        GridOptions options;
        std::vector<Child> children;

        template <typename... Children>
            requires (std::is_base_of_v<Component, std::remove_cvref_t<Children>> && ...)
        explicit Grid(GridOptions opts = {}, Children&&... kids)
            : options(std::move(opts)) {
            children.reserve(sizeof...(kids));
            (children.push_back(make_child(std::forward<Children>(kids))), ...);
        }

        template <typename T>
        void add(T&& kid) {
            children.push_back(make_child(std::forward<T>(kid)));
            invalidate_layout();
        }

        void clear() {
            children.clear();
            invalidate_layout();
        }

        void invalidate_layout() { valid_ = false; }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float /*available_h*/) override {
            layout(available_w);
            return { options.expand_x ? available_w : inner_w_ + 2.0f * pad_, height_ };
        }

        void render(Rectangle bounds) override {
            layout(bounds.width);
            const float top = bounds.y + pad_;
            auto first = rows_.begin();
            float limit = FLT_MAX;
            if (options.virtualize_rows && options.gap_y >= 0.0f) {
                if (const auto clip = detail::current_scissor()) {
                    if (clip->height <= 0.0f || clip->width <= 0.0f) return;
                    const float margin = std::max(0.0f, options.overscan) * scale_;
                    const float start = clip->y - top - margin;
                    limit = clip->y + clip->height - top + margin;
                    first = std::lower_bound(first, rows_.end(), start,
                        [](const Row& row, float y) { return row.y + row.height < y; });
                }
            }

            for (auto it = first; it != rows_.end() && it->y <= limit; ++it) {
                const Row& row = *it;
                for (size_t j = row.begin; j < row.end; ++j) {
                    const auto& cell = cells_[j];
                    const float x = bounds.x + pad_ + float(j - row.begin) * (col_w_ + gap_x_);
                    const float h = options.equal_row_height ? row.height : cell.height;
                    auto& child = children[cell.index];
                    if (child) child->render({ x, top + row.y, col_w_, h });
                }
            }
        }

    private:
        struct Cell { size_t index; float height; };
        struct Row { size_t begin, end; float y, height; };
        std::vector<Cell> cells_;
        std::vector<Row> rows_;
        bool valid_ = false;
        size_t count_ = 0;
        int cols_ = 0;
        float inner_w_ = 0, col_w_ = 0, height_ = 0, scale_ = 0, pad_ = 0, gap_x_ = 0, gap_y_ = 0;

        void layout(float width) {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float gx = options.gap_x * s;
            const float gy = options.gap_y * s;
            const float inner = std::max(1.0f, width - 2.0f * pad);
            const int cols = resolve_columns(inner, gx, s);
            if (options.virtualize_rows && valid_ && count_ == children.size() &&
                scale_ == s && inner_w_ == inner && pad_ == pad &&
                gap_x_ == gx && gap_y_ == gy && cols_ == cols) return;

            valid_ = false;
            count_ = children.size();
            scale_ = s;
            inner_w_ = inner;
            pad_ = pad;
            gap_x_ = gx;
            gap_y_ = gy;
            cols_ = cols;
            col_w_ = std::max(1.0f, (inner - gx * float(cols - 1)) / float(cols));
            cells_.clear();
            rows_.clear();
            cells_.reserve(count_);
            float y = 0.0f;
            for (size_t i = 0; i < count_; ++i) {
                if (!children[i]) continue;
                if (cells_.size() % size_t(cols) == 0) {
                    if (!rows_.empty()) y += rows_.back().height + gy;
                    rows_.push_back({ cells_.size(), cells_.size(), y, 0.0f });
                }
                const float h = children[i]->measure(col_w_, FLT_MAX).height;
                cells_.push_back({ i, h });
                Row& row = rows_.back();
                row.end = cells_.size();
                row.height = std::max(row.height, h);
            }
            height_ = 2.0f * pad + (rows_.empty() ? 0.0f : y + rows_.back().height);
            valid_ = options.virtualize_rows;
        }

        int resolve_columns(float inner_w, float gap_x, float s) const {
            if (options.columns > 0) return options.columns;
            const float min_w = std::max(40.0f * s, options.min_column_width * s);
            return std::max(1, static_cast<int>(floorf((inner_w + gap_x) / (min_w + gap_x))));
        }
    };

    struct SplitRowOptions {
        float gap = 8.0f;
        Align align = Align::Center;
        bool expand_x = true;
    };

    struct SplitRow : Component {
        Child left;
        Child right;
        SplitRowOptions options;

        template <typename LeftT, typename RightT>
            requires std::is_base_of_v<Component, std::remove_cvref_t<LeftT>>&&
        std::is_base_of_v<Component, std::remove_cvref_t<RightT>>
            SplitRow(LeftT&& l, RightT&& r, SplitRowOptions opts = {})
            : left(make_child(std::forward<LeftT>(l))),
            right(make_child(std::forward<RightT>(r))),
            options(std::move(opts)) {
        }

        bool expands_x() const override { return options.expand_x; }

        LayoutSize measure(float available_w, float available_h) override {
            HorizontalList row({ .gap = options.gap, .align = options.align, .expand_x = options.expand_x });
            if (left) row.children.push_back(Child(left.get()));
            row.children.push_back(make_child(Spacer::flex()));
            if (right) row.children.push_back(Child(right.get()));
            return row.measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            HorizontalList row({ .gap = options.gap, .align = options.align, .expand_x = options.expand_x });
            if (left) row.children.push_back(Child(left.get()));
            row.children.push_back(make_child(Spacer::flex()));
            if (right) row.children.push_back(Child(right.get()));
            row.render(bounds);
        }
    };

    struct PageHeaderOptions {
        std::string title;
        std::string subtitle;
        bool divider = true;
        float gap = 12.0f;
    };

    struct PageHeader : Component {
        PageHeaderOptions options;
        Child right;

        explicit PageHeader(PageHeaderOptions opts = {})
            : options(std::move(opts)) {
        }

        template <typename RightT>
            requires std::is_base_of_v<Component, std::remove_cvref_t<RightT>>
        PageHeader(PageHeaderOptions opts, RightT&& r)
            : options(std::move(opts)), right(make_child(std::forward<RightT>(r))) {
        }

        bool expands_x() const override { return true; }

        LayoutSize measure(float available_w, float available_h) override {
            BoldText title_text(options.title, { .size = TextSize::SuperTitle });
            Text subtitle_text(options.subtitle, { .profile = Profile::TextDisabled, .size = TextSize::Regular });
            VerticalList heading({ .gap = 4.0f }, title_text);
            if (!options.subtitle.empty()) heading.add(subtitle_text);

            Divider divider;
            VerticalList root({ .gap = options.gap, .align = Align::Stretch });
            if (right) {
                SplitRow top(heading, *right, { .gap = options.gap, .align = Align::Center });
                root.add(top);
                if (options.divider) root.add(divider);
                return root.measure(available_w, available_h);
            }
            root.add(heading);
            if (options.divider) root.add(divider);
            return root.measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            BoldText title_text(options.title, { .size = TextSize::SuperTitle });
            Text subtitle_text(options.subtitle, { .profile = Profile::TextDisabled, .size = TextSize::Regular });
            VerticalList heading({ .gap = 4.0f }, title_text);
            if (!options.subtitle.empty()) heading.add(subtitle_text);

            Divider divider;
            VerticalList root({ .gap = options.gap, .align = Align::Stretch });
            if (right) {
                SplitRow top(heading, *right, { .gap = options.gap, .align = Align::Center });
                root.add(top);
                if (options.divider) root.add(divider);
                root.render(bounds);
                return;
            }
            root.add(heading);
            if (options.divider) root.add(divider);
            root.render(bounds);
        }
    };

    struct ScrollableGrid : Component {
        ScrollView scroll;

        explicit ScrollableGrid(GridOptions opts = {}, float wheel_speed = 48.0f)
            : scroll(Grid(normalize_opts(std::move(opts))), { .wheel_speed = wheel_speed }) {
        }

        bool expands_x() const override { return true; }
        bool expands_y() const override { return true; }

        Grid& grid() { return *static_cast<Grid*>(scroll.content.get()); }
        const Grid& grid() const { return *static_cast<const Grid*>(scroll.content.get()); }

        template <typename T>
        void add(T&& kid) { grid().add(std::forward<T>(kid)); }

        void clear() { grid().clear(); }

        LayoutSize measure(float available_w, float available_h) override {
            return scroll.measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            scroll.render(bounds);
        }

    private:
        static GridOptions normalize_opts(GridOptions opts) {
            opts.expand_x = true;
            if (opts.padding <= 0.0f) opts.padding = 16.0f;
            return opts;
        }
    };

    struct TabView : Component {
        std::unordered_map<std::string, Child> views;
        Child fallback;
        std::string active_name;
        std::function<void(const std::string&)> on_fallback;

        bool expands_x() const override { return true; }
        bool expands_y() const override { return true; }

        template <typename T>
        void add(const std::string& name, T&& view) {
            views[name] = make_child(std::forward<T>(view));
        }

        template <typename T>
        void set_fallback(T&& view, std::function<void(const std::string&)> on_show = {}) {
            fallback = make_child(std::forward<T>(view));
            on_fallback = std::move(on_show);
        }

        void show(const std::string& name) {
            active_name = name;
            if (views.find(name) == views.end() && on_fallback) on_fallback(name);
        }

        Component* current() const {
            //if (not active_name.empty())
            if (auto it = views.find(active_name); it != views.end() && it->second)
                return it->second.get();

            return fallback.get();
        }

        LayoutSize measure(float available_w, float available_h) override {
            if (Component* c = current()) return c->measure(available_w, available_h);
            return { 0.0f, 0.0f };
        }

        void render(Rectangle bounds) override {
            if (Component* c = current()) c->render(bounds);
        }
    };

    inline std::string format_price(double amount, const std::string& currency = "$") {
        char raw[64];
        std::snprintf(raw, sizeof(raw), "%.2f", std::fabs(amount));
        std::string num(raw);
        const size_t dot = num.find('.');
        const std::string int_part = (dot == std::string::npos) ? num : num.substr(0, dot);
        const std::string frac_part = (dot == std::string::npos) ? "" : num.substr(dot);

        std::string grouped;
        const size_t n = int_part.size();
        for (size_t i = 0; i < n; ++i) {
            if (i > 0 && ((n - i) % 3 == 0)) grouped.push_back(',');
            grouped.push_back(int_part[i]);
        }
        return (amount < 0.0 ? "-" : "") + currency + grouped + frac_part;
    }

    // ------------------------------------------------------------------
    // Notice modal overlay
    // ------------------------------------------------------------------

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

    // ------------------------------------------------------------------
    // Traffic lights
    // ------------------------------------------------------------------

    struct TrafficLights {
        CircleButton min_btn{ Rgba(254, 188, 46, 100), 6.0f };
        CircleButton max_btn{ Rgba(40, 200, 64, 100), 6.0f };
        CircleButton close_btn{ Rgba(255, 95, 87, 100), 6.0f };
        float spacing = 8.0f;

        LayoutSize measure() const {
            const float s = g_ctx.dpi_scale;
            const float d = 12.0f * s;
            const float sp = spacing * s;
            return { d * 3.0f + sp * 2.0f, d };
        }

        TrafficLightAction render(Rectangle bounds) {
            const float s = g_ctx.dpi_scale;
            const float d = 12.0f * s;
            const float sp = spacing * s;
            const float y = bounds.y + (bounds.height - d) * 0.5f;

            TrafficLightAction action = TrafficLightAction::None;
            min_btn.on_click = [&]() { action |= TrafficLightAction::Minimize; };
            max_btn.on_click = [&]() { action |= TrafficLightAction::Maximize; };
            close_btn.on_click = [&]() { action |= TrafficLightAction::Close; };

            min_btn.render({ bounds.x, y, d, d });
            max_btn.render({ bounds.x + d + sp, y, d, d });
            close_btn.render({ bounds.x + (d + sp) * 2.0f, y, d, d });

            min_btn.on_click = {};
            max_btn.on_click = {};
            close_btn.on_click = {};
            return action;
        }
    };

    // ------------------------------------------------------------------
    // Dynamic scrollable tab bar with dropdown
    // ------------------------------------------------------------------

    struct TabItemData {
        int tab_id = 0;
        Label label;
        float hover_anim = 0.0f;
        float active_anim = 0.0f;
        float close_hover_anim = 0.0f;
    };

    struct TabsOptions {
        std::vector<Label> initial_tabs = { "Dashboard" };
        std::vector<Label> available_tabs = { "Dashboard", "Customers", "Services", "Documents", "Invoices" };
        bool closable = true;
        bool addable = true;
        bool animate_dropdown = true;
        std::optional<Shadow> shadow;
        tab_select_callback_t on_select;
    };

    struct TabsList : Component {
        TabsOptions options;
        tab_select_callback_t on_select;

        std::vector<TabItemData> tabs;
        int active_tab_id = -1;
        int next_tab_id = 1;

        bool scroll_to_end = false;
        float scroll_x = 0.0f;
        float content_w = 0.0f;
        bool dragging_bar = false;
        float drag_offset = 0.0f;

        float plus_hover = 0.0f;
        Rectangle plus_btn_rect = {};

        bool dropdown_open = false;
        bool dropdown_closing = false;
        int dropdown_opened_frame = -1;
        float dropdown_progress = 0.0f;
        float dropdown_t = 0.0f;
        Vector2 dropdown_anchor = {};
        std::vector<float> dropdown_hovers;

        explicit TabsList(TabsOptions opts = {})
            : options(std::move(opts)) {
            on_select = std::move(options.on_select);
            options.on_select = {};
            for (const auto& tab_label : options.initial_tabs) {
                tabs.push_back(TabItemData{ next_tab_id++, tab_label });
            }
            if (!tabs.empty()) active_tab_id = tabs.front().tab_id;
            dropdown_hovers.assign(options.available_tabs.size(), 0.0f);
        }

        bool expands_x() const override { return true; }

        const std::string& active_tab_title() const {
            static const std::string empty;
            for (const auto& tab : tabs) {
                if (tab.tab_id == active_tab_id) return tab.label.text();
            }
            return empty;
        }

        void add_tab(Label tab_label, bool select = true) {
            tabs.push_back(TabItemData{ next_tab_id++, std::move(tab_label) });
            if (select) {
                active_tab_id = tabs.back().tab_id;
                scroll_to_end = true;
                if (on_select) on_select(tabs.back().label.text());
            }
        }

        LayoutSize measure(float available_w, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            return { std::max(60.0f * s, available_w), 32.0f * s };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const float dt = std::min(GetFrameTime(), 0.05f);

            if (is_rect_hovered(bounds)) {
                const float wheel = GetMouseWheelMove();
                if (wheel != 0.0f) scroll_x -= wheel * 40.0f;
            }

            float max_scroll = std::max(0.0f, content_w - bounds.width);
            scroll_x = std::clamp(scroll_x, 0.0f, max_scroll);

            float cursor_x = bounds.x - scroll_x;
            const float tab_h = 28.0f * s;
            const float tab_gap = 4.0f * s;
            const float tab_y = bounds.y;

            float font_size = 16.0f;
            const detail::UiFont* f = current_font(&font_size);

            bool selection_changed = false;
            std::string selected_title;

            detail::push_scissor(bounds);

            for (size_t i = 0; i < tabs.size(); ++i) {
                if (i > 0) cursor_x += tab_gap;

                TabItemData& tab = tabs[i];
                const bool selected = (tab.tab_id == active_tab_id);
                const bool can_close = options.closable && (tabs.size() > 1);

                tab.active_anim += ((selected ? 1.0f : 0.0f) - tab.active_anim) * std::clamp(dt * 14.0f, 0.0f, 1.0f);

                const LayoutSize lbl_sz = tab.label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
                const float close_btn_w = can_close ? (18.0f * s) : 0.0f;
                const float pad_x = 12.0f * s;
                const float w = lbl_sz.width + pad_x * 2.0f + close_btn_w;
                const Rectangle r = { cursor_x, tab_y, w, tab_h };
                cursor_x += w;

                const bool in_tab_rect = is_rect_hovered(r);
                const Vector2 close_center = { r.x + r.width - pad_x * 0.5f - 6.0f * s, r.y + tab_h * 0.5f };
                const float close_radius = 7.0f * s;
                bool in_close_circle = false;
                if (can_close && in_tab_rect) {
                    const Vector2 m = GetMousePosition();
                    const float dx = m.x - close_center.x;
                    const float dy = m.y - close_center.y;
                    const float hit_r = close_radius + 3.0f * s;
                    in_close_circle = (dx * dx + dy * dy <= hit_r * hit_r);
                }

                const widget_id_t tab_wid = hash_id_with_seed("TabItem", id ^ static_cast<widget_id_t>(tab.tab_id * 2654435761u));
                const widget_id_t close_wid = hash_id_with_seed("TabClose", id ^ static_cast<widget_id_t>(tab.tab_id * 2654435761u));

                bool close_hovered = false;
                bool close_held = false;
                const bool close_clicked = can_close && item_behavior(close_wid, in_close_circle, &close_hovered, &close_held);

                bool tab_hovered = false;
                bool tab_held = false;
                bool clicked = item_behavior(tab_wid, in_tab_rect && !in_close_circle, &tab_hovered, &tab_held);

                tab.hover_anim += (((tab_hovered || close_hovered) ? 1.0f : 0.0f) - tab.hover_anim) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
                if (can_close) {
                    tab.close_hover_anim += ((close_hovered ? 1.0f : 0.0f) - tab.close_hover_anim) * std::clamp(dt * 14.0f, 0.0f, 1.0f);
                    if (close_clicked) clicked = false;
                }

                const Rgba bg_col = Rgba::lerp(
                    Rgba::lerp(g_style.color(ColorSlot::TabBgInactive), g_style.color(ColorSlot::TabBgHover), tab.hover_anim),
                    g_style.color(ColorSlot::TabBgActive),
                    tab.active_anim
                );

                const Shadow& tab_sh = options.shadow ? *options.shadow : g_style.tab_shadow;
                detail::draw_sdf_rect(
                    r, 7.0f * s, apply_content_alpha(bg_col.to_color()),
                    (tab.active_anim > 0.01f) ? (1.0f * s) : 0.0f,
                    apply_content_alpha(Rgba::from_float(1.0f, 1.0f, 1.0f, 0.08f * tab.active_anim).to_color()),
                    (tab.active_anim > 0.01f) ? (tab_sh.spread * s) : 0.0f,
                    { tab_sh.offset.x * s, tab_sh.offset.y * s },
                    apply_content_alpha(tab_sh.effective_color(tab.active_anim).to_color())
                );

                const Rgba text_col = Rgba::lerp(
                    g_style.color(ColorSlot::TabTextInactive),
                    g_style.color(ColorSlot::TabTextActive),
                    std::max(tab.hover_anim, tab.active_anim)
                );
                const Rectangle lbl_rect = {
                    r.x + pad_x,
                    r.y + (tab_h - lbl_sz.height) * 0.5f,
                    lbl_sz.width,
                    lbl_sz.height
                };
                tab.label.render(lbl_rect, &text_col, 1.0f, TextSize::Regular, false);

                if (can_close) {
                    if (tab.close_hover_anim > 0.01f) {
                        detail::draw_sdf_rect(
                            { close_center.x - close_radius, close_center.y - close_radius, close_radius * 2.0f, close_radius * 2.0f },
                            close_radius,
                            apply_content_alpha(Rgba::from_float(1.0f, 1.0f, 1.0f, tab.close_hover_anim * 0.15f).to_color())
                        );
                    }
                    const float cr = 3.5f * s;
                    const Color x_col = apply_content_alpha(
                        Rgba::lerp(g_style.color(ColorSlot::TabTextInactive), g_style.color(ColorSlot::TabTextActive), tab.close_hover_anim).to_color());
                    detail::draw_sdf_line({ close_center.x - cr, close_center.y - cr },
                        { close_center.x + cr, close_center.y + cr }, 1.4f * s, x_col);
                    detail::draw_sdf_line({ close_center.x + cr, close_center.y - cr },
                        { close_center.x - cr, close_center.y + cr }, 1.4f * s, x_col);
                }

                if (clicked) {
                    if (active_tab_id != tab.tab_id) {
                        active_tab_id = tab.tab_id;
                        selection_changed = true;
                        selected_title = tab.label.text();
                    }
                }
                else if (close_clicked) {
                    const bool closing_active = (active_tab_id == tab.tab_id);
                    if (closing_active) {
                        if (i + 1 < tabs.size()) active_tab_id = tabs[i + 1].tab_id;
                        else if (i > 0) active_tab_id = tabs[i - 1].tab_id;
                    }
                    tabs.erase(tabs.begin() + static_cast<ptrdiff_t>(i));
                    if (closing_active) {
                        selection_changed = true;
                        selected_title = active_tab_title();
                    }
                    break;
                }
            }

            if (options.addable) {
                if (!tabs.empty()) cursor_x += tab_gap;
                const float size = 28.0f * s;
                const Rectangle r = { cursor_x, tab_y, size, size };
                cursor_x += size;

                const widget_id_t plus_id = hash_id_with_seed("TabPlus", id);
                bool hovered = false;
                bool held = false;
                const bool clicked = item_behavior(plus_id, is_rect_hovered(r), &hovered, &held);

                plus_hover += ((hovered ? 1.0f : 0.0f) - plus_hover) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
                const Rgba bg_col = Rgba::lerp(
                    g_style.color(ColorSlot::TabBgHover).with_alpha(0.30f),
                    g_style.color(ColorSlot::TabBgHover).with_alpha(0.95f),
                    plus_hover
                );
                detail::draw_sdf_rect(r, 7.0f * s, apply_content_alpha(bg_col.to_color()));

                const Vector2 center = { r.x + size * 0.5f, r.y + size * 0.5f };
                const float arm = 4.5f * s;
                const Color plus_col = apply_content_alpha(
                    Rgba::lerp(g_style.color(ColorSlot::TabTextInactive), g_style.color(ColorSlot::TabTextActive), plus_hover).to_color());
                detail::draw_sdf_line({ center.x - arm, center.y }, { center.x + arm, center.y }, 1.5f * s, plus_col);
                detail::draw_sdf_line({ center.x, center.y - arm }, { center.x, center.y + arm }, 1.5f * s, plus_col);

                if (clicked) {
                    open_dropdown(r, s);
                }
            }

            detail::pop_scissor();

            content_w = std::max(0.0f, cursor_x - (bounds.x - scroll_x));
            max_scroll = std::max(0.0f, content_w - bounds.width);
            if (scroll_to_end) {
                scroll_x = max_scroll;
                scroll_to_end = false;
            }
            scroll_x = std::clamp(scroll_x, 0.0f, max_scroll);

            if (max_scroll > 1.0f) {
                const float bar_h = g_style.scrollbar_size;
                const float track_w = bounds.width;
                const float thumb_w = std::max(24.0f, track_w * (bounds.width / content_w));
                const float thumb_x = bounds.x + (track_w - thumb_w) * (scroll_x / max_scroll);
                const Rectangle thumb_rect = { thumb_x, bounds.y + bounds.height - bar_h, thumb_w, bar_h };

                const widget_id_t bar_id = hash_id_with_seed("TabHScrollBar", id);
                const bool bar_allow_hover = (g_ctx.active_item_id == 0 && (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
                    || (g_ctx.active_item_id == bar_id);
                const bool thumb_hovered = bar_allow_hover && is_rect_hovered({ thumb_rect.x, thumb_rect.y - 4.0f, thumb_rect.width, thumb_rect.height + 6.0f });
                if (thumb_hovered && g_ctx.active_item_id == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    dragging_bar = true;
                    drag_offset = GetMousePosition().x - thumb_x;
                    g_ctx.active_item_id = bar_id;
                }
                if (dragging_bar) {
                    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                        const float new_thumb_x = std::clamp(GetMousePosition().x - drag_offset, bounds.x, bounds.x + track_w - thumb_w);
                        scroll_x = ((new_thumb_x - bounds.x) / std::max(1.0f, track_w - thumb_w)) * max_scroll;
                    }
                    else {
                        dragging_bar = false;
                    }
                }
                mark_item_interaction(thumb_hovered, dragging_bar);

                const Rgba grab_col = dragging_bar
                    ? g_style.color(ColorSlot::ScrollbarGrabActive)
                    : (thumb_hovered ? g_style.color(ColorSlot::ScrollbarGrabHovered) : g_style.color(ColorSlot::ScrollbarGrab));
                detail::draw_sdf_rect(thumb_rect, bar_h * 0.5f, apply_content_alpha(grab_col.to_color()));
            }

            if (render_dropdown(bounds, s, dt, selected_title)) {
                selection_changed = true;
            }

            if (selection_changed && on_select) {
                on_select(selected_title);
            }
        }

    private:
        void open_dropdown(Rectangle trigger_rect, float s) {
            plus_btn_rect = trigger_rect;
            dropdown_anchor = { trigger_rect.x, trigger_rect.y + trigger_rect.height + 4.0f * s };
            dropdown_open = true;
            dropdown_closing = false;
            dropdown_progress = 1.0f - std::cbrtf(std::clamp(1.0f - dropdown_t, 0.0f, 1.0f));
            dropdown_opened_frame = g_ctx.frame_index;
            g_ctx.popup_active_this_frame = true;
            g_ctx.focused_input_id = 0;
        }

        void close_dropdown() {
            if (!dropdown_open || dropdown_closing) return;
            if (!options.animate_dropdown) {
                dropdown_open = false;
                dropdown_closing = false;
                dropdown_progress = 0.0f;
                dropdown_t = 0.0f;
                return;
            }
            dropdown_closing = true;
            dropdown_progress = std::sqrt(std::clamp(1.0f - dropdown_t, 0.0f, 1.0f));
        }

        bool render_dropdown(Rectangle bar_bounds, float s, float dt, std::string& out_selected_title) {
            if (!dropdown_open) {
                dropdown_t = 0.0f;
                dropdown_progress = 0.0f;
                dropdown_closing = false;
                return false;
            }

            const float safe_dt = std::clamp(dt, 0.0f, 1.0f / 30.0f);
            if (!options.animate_dropdown) {
                if (dropdown_closing) {
                    dropdown_open = false;
                    dropdown_closing = false;
                    dropdown_t = 0.0f;
                    dropdown_progress = 0.0f;
                    return false;
                }
                dropdown_progress = 1.0f;
                dropdown_t = 1.0f;
            }
            else if (dropdown_closing) {
                dropdown_progress = std::min(1.0f, dropdown_progress + safe_dt / 0.12f);
                dropdown_t = 1.0f - dropdown_progress * dropdown_progress;
                if (dropdown_progress >= 1.0f) {
                    dropdown_open = false;
                    dropdown_closing = false;
                    dropdown_progress = 0.0f;
                    dropdown_t = 0.0f;
                    return false;
                }
            }
            else {
                dropdown_progress = std::min(1.0f, dropdown_progress + safe_dt / 0.16f);
                const float inv = 1.0f - dropdown_progress;
                dropdown_t = 1.0f - inv * inv * inv;
            }

            if (!dropdown_closing) {
                g_ctx.popup_active_this_frame = true;
            }

            const int item_count = static_cast<int>(options.available_tabs.size());
            if (dropdown_hovers.size() != options.available_tabs.size()) {
                dropdown_hovers.assign(options.available_tabs.size(), 0.0f);
            }

            const float pad = 6.0f * s;
            const float spacing = 3.0f * s;
            float max_label_w = 0.0f;
            float max_label_h = 0.0f;
            std::vector<LayoutSize> label_sizes;
            label_sizes.reserve(static_cast<size_t>(item_count));
            for (int i = 0; i < item_count; ++i) {
                const LayoutSize lsz = options.available_tabs[static_cast<size_t>(i)].measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
                label_sizes.push_back(lsz);
                max_label_w = std::max(max_label_w, lsz.width);
                max_label_h = std::max(max_label_h, lsz.height);
            }
            const float item_w = std::max(145.0f * s, max_label_w + 20.0f * s);
            const float item_h = std::max(28.0f * s, max_label_h + 8.0f * s);
            const float menu_w = item_w + pad * 2.0f;
            const float menu_h = pad * 2.0f + item_count * item_h + std::max(0, item_count - 1) * spacing;
            const float anchor_x = std::clamp(dropdown_anchor.x, bar_bounds.x, std::max(bar_bounds.x, bar_bounds.x + bar_bounds.width - menu_w));
            const Rectangle menu_rect = { anchor_x, dropdown_anchor.y, menu_w, menu_h };

            int selected_index = -1;
            std::vector<float> hovers_copy(static_cast<size_t>(item_count), 0.0f);

            if (!dropdown_closing) {
                g_ctx.bypass_popup_block = true;
                const Vector2 m = GetMousePosition();
                const bool just_opened = (dropdown_opened_frame == g_ctx.frame_index);
                const bool mouse_in_menu = CheckCollisionPointRec(m, menu_rect);

                for (int i = 0; i < item_count; ++i) {
                    const Rectangle item_rect = {
                        menu_rect.x + pad,
                        menu_rect.y + pad + static_cast<float>(i) * (item_h + spacing),
                        item_w,
                        item_h
                    };
                    const widget_id_t item_wid = hash_id_with_seed("TabDropItem", id ^ static_cast<widget_id_t>(i + 1));
                    bool hovered = false;
                    bool held = false;
                    if (item_behavior(item_wid, !just_opened && CheckCollisionPointRec(m, item_rect), &hovered, &held)) {
                        selected_index = i;
                        close_dropdown();
                    }
                    float& h = dropdown_hovers[static_cast<size_t>(i)];
                    h = hovered ? 1.0f : 0.0f;
                    hovers_copy[static_cast<size_t>(i)] = h;
                }

                if (!just_opened && ((!mouse_in_menu && g_ctx.active_item_id == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ESCAPE))) {
                    close_dropdown();
                }
                g_ctx.bypass_popup_block = false;
            }
            else {
                for (int i = 0; i < item_count; ++i) {
                    hovers_copy[static_cast<size_t>(i)] = dropdown_hovers[static_cast<size_t>(i)];
                }
            }

            if (dropdown_open) {
                const float alpha = std::clamp(dropdown_t, 0.0f, 1.0f);
                const float scale = options.animate_dropdown ? (0.80f + 0.20f * alpha) : 1.0f;
                const std::vector<Label> labels_copy = options.available_tabs;

                g_ctx.deferred_overlays.push_back([=]() {
                    if (alpha < 0.001f) return;

                    // Scale from the top-left corner (menu_rect.x, menu_rect.y)
                    const Rectangle scaled_menu = {
                        menu_rect.x,
                        menu_rect.y,
                        menu_rect.width * scale,
                        menu_rect.height * scale
                    };
                    const Shadow drop_sh = g_style.dropdown_shadow;
                    detail::draw_sdf_rect(
                        scaled_menu,
                        10.0f * s * scale,
                        g_style.color(ColorSlot::PopupBg).with_alpha(alpha).to_color(),
                        g_style.popup_border_size,
                        g_style.color(ColorSlot::Border).with_alpha(alpha).to_color(),
                        drop_sh.spread * s * scale,
                        { drop_sh.offset.x * s * scale, drop_sh.offset.y * s * scale },
                        drop_sh.effective_color(alpha).to_color()
                    );

                    for (int i = 0; i < item_count; ++i) {
                        const float h = hovers_copy[static_cast<size_t>(i)];
                        const Rectangle item_rect = {
                            scaled_menu.x + pad * scale,
                            scaled_menu.y + (pad + static_cast<float>(i) * (item_h + spacing)) * scale,
                            item_w * scale,
                            item_h * scale
                        };

                        if (h > 0.01f) {
                            const Rgba col = g_style.color(ColorSlot::Button).with_alpha(alpha * h);
                            detail::draw_sdf_rect(item_rect, 6.0f * s * scale, col.to_color());
                        }

                        const Rgba text_col = Rgba::lerp(
                            g_style.color(ColorSlot::TabTextInactive),
                            g_style.color(ColorSlot::TabTextActive),
                            h
                        );
                        const float lbl_h = label_sizes[static_cast<size_t>(i)].height * scale;
                        const Rectangle lbl_rect = {
                            item_rect.x + 10.0f * s * scale,
                            item_rect.y + (item_rect.height - lbl_h) * 0.5f,
                            std::max(0.0f, item_rect.width - 20.0f * s * scale),
                            lbl_h
                        };
                        labels_copy[static_cast<size_t>(i)].render(lbl_rect, &text_col, alpha, TextSize::Regular, false, scale);
                    }
                    });
            }

            if (selected_index >= 0) {
                tabs.push_back(TabItemData{ next_tab_id++, options.available_tabs[static_cast<size_t>(selected_index)] });
                active_tab_id = tabs.back().tab_id;
                scroll_to_end = true;
                out_selected_title = tabs.back().label.text();
                return true;
            }
            return false;
        }
    };

    // ------------------------------------------------------------------
    // Window (Card or Panel)
    // ------------------------------------------------------------------

    struct WindowOptions {
        WindowMode mode = WindowMode::Panel;
        float width = 320.0f;
        float padding = 24.0f;
        float topbar_height = 0.0f;
        float topbar_gap = -1.0f;
        bool show_traffic_lights = true;
    };

    struct Window : Component {
        WindowOptions options;
        Child topbar;
        Child body;
        TrafficLights traffic_lights;
        float cached_card_h = 0.0f;

        template <typename TopT, typename BodyT>
        Window(WindowOptions opts, TopT&& top, BodyT&& content)
            : options(std::move(opts)),
            topbar(make_child(std::forward<TopT>(top))),
            body(make_child(std::forward<BodyT>(content))) {
        }

        template <typename BodyT>
        Window(WindowOptions opts, BodyT&& content)
            : options(std::move(opts)),
            body(make_child(std::forward<BodyT>(content))) {
        }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float inner_w = (options.mode == WindowMode::Card)
                ? std::max(1.0f, options.width * s - pad * 2.0f)
                : std::max(1.0f, available_w - pad * 2.0f);
            const float topbar_h = measure_topbar_height(inner_w, s);
            const float topbar_gap = resolve_topbar_gap(s);
            const bool has_topbar = static_cast<bool>(topbar) || options.show_traffic_lights;
            const bool explicit_topbar = (options.topbar_height > 0.0f);
            const float header_top = explicit_topbar ? 0.0f : pad;
            const LayoutSize body_sz = body ? body->measure(inner_w, available_h) : LayoutSize{};
            const float total_w = (options.mode == WindowMode::Card) ? (options.width * s) : available_w;
            const float header_bottom = has_topbar ? (header_top + topbar_h + topbar_gap) : pad;
            const float total_h = header_bottom + body_sz.height + pad;
            return { total_w, std::max(100.0f * s, total_h) };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const bool maximized = (options.mode == WindowMode::Panel) && detail::is_app_maximized();

            const float inner_x = bounds.x + pad;
            const float inner_y = bounds.y + pad;
            const float inner_w = std::max(1.0f, bounds.width - pad * 2.0f);

            const float topbar_h = measure_topbar_height(inner_w, s);
            const float topbar_gap = resolve_topbar_gap(s);
            const bool has_topbar = static_cast<bool>(topbar) || options.show_traffic_lights;
            const bool explicit_topbar = (options.topbar_height > 0.0f);
            const float topbar_top = explicit_topbar ? bounds.y : inner_y;

            if (has_topbar) {
                const Rectangle header_bounds = compute_header_bounds(bounds, s);
                const float lights_gap = 16.0f * s;
                const LayoutSize lights_sz = options.show_traffic_lights ? traffic_lights.measure() : LayoutSize{};
                const float top_avail_w = std::max(0.0f, inner_w - (options.show_traffic_lights ? (lights_sz.width + lights_gap) : 0.0f));

                if (topbar) {
                    const LayoutSize top_sz = topbar->measure(top_avail_w, topbar_h);
                    const float cw = topbar->expands_x() ? top_avail_w : std::min(top_avail_w, top_sz.width);
                    const float ch = std::min(topbar_h, top_sz.height);
                    const float cy = explicit_topbar
                        ? std::min(inner_y, topbar_top + std::max(0.0f, topbar_h - ch))
                        : (topbar_top + (topbar_h - ch) * 0.5f);
                    topbar->render({ inner_x, cy, cw, ch });
                }

                if (options.show_traffic_lights) {
                    const Rectangle lights_rect = {
                        inner_x + inner_w - lights_sz.width,
                        topbar_top + (topbar_h - lights_sz.height) * 0.5f,
                        lights_sz.width,
                        lights_sz.height
                    };
                    const TrafficLightAction action = traffic_lights.render(lights_rect);
                    if (has_action(action, TrafficLightAction::Close) && on_close_requested) on_close_requested();
                    if (has_action(action, TrafficLightAction::Minimize)) detail::minimize_app_window();
                    if (options.mode == WindowMode::Panel && has_action(action, TrafficLightAction::Maximize)) {
                        if (maximized) detail::restore_app_window();
                        else detail::maximize_app_window();
                    }
                }

                if (options.mode == WindowMode::Panel &&
                    !is_input_blocked() && !g_ctx.any_item_hovered && !g_ctx.any_item_active &&
                    CheckCollisionPointRec(GetMousePosition(), header_bounds) &&
                    IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                {
                    const double now = GetTime();
                    if (now - g_ctx.last_header_click_time <= 0.35) {
                        g_ctx.last_header_click_time = -10.0;
                        g_ctx.dragging_window = false;
                        if (maximized) detail::restore_app_window();
                        else detail::maximize_app_window();
                    }
                    else {
                        g_ctx.last_header_click_time = now;
                    }
                }
            }

            if (body) {
                const float body_y = has_topbar ? (topbar_top + topbar_h + topbar_gap) : inner_y;
                const float body_h = std::max(0.0f, (bounds.y + bounds.height - pad) - body_y);
                body->render({ inner_x, body_y, inner_w, body_h });
            }
        }

        void render_frame(float pop_alpha, float pop_scale, float content_alpha,
            NoticeModal* modal, callback_t close_cb) {
            on_close_requested = std::move(close_cb);

            begin_frame();
            g_ctx.content_alpha = content_alpha;

            const float s = g_ctx.dpi_scale;
            const bool is_card = (options.mode == WindowMode::Card);
            const bool maximized = !is_card && detail::is_app_maximized();
            const float shadow_pad = maximized ? 0.0f : (38.0f * s);

            Rectangle win_rect = {};
            if (is_card) {
                const LayoutSize card_sz = measure(options.width * s, 0.0f);
                win_rect = { shadow_pad, shadow_pad, card_sz.width, card_sz.height };
            }
            else {
                win_rect = {
                    shadow_pad,
                    shadow_pad,
                    std::max(100.0f, static_cast<float>(GetScreenWidth()) - shadow_pad * 2.0f),
                    std::max(100.0f, static_cast<float>(GetScreenHeight()) - shadow_pad * 2.0f)
                };
            }

            const Vector2 center = { win_rect.x + win_rect.width * 0.5f, win_rect.y + win_rect.height * 0.5f };

            if (maximized) push_style_var(StyleVar::WindowRounding, 0.0f);

            const bool using_pop_pass = (pop_alpha < 0.999f || fabsf(pop_scale - 1.0f) > 0.001f);
            detail::begin_ui_frame(win_rect, maximized, using_pop_pass);
            if (using_pop_pass) detail::begin_pop_pass();
            detail::begin_ui_blend();

            const Shadow& win_sh = g_style.window_shadow;
            detail::draw_sdf_rect(
                win_rect,
                g_style.window_rounding,
                g_style.color(ColorSlot::WindowBg).to_color(),
                g_style.window_border_size,
                g_style.color(ColorSlot::Border).to_color(),
                maximized ? 0.0f : (win_sh.spread * s),
                { maximized ? 0.0f : (win_sh.offset.x * s), maximized ? 0.0f : (win_sh.offset.y * s) },
                win_sh.effective_color().to_color(),
                maximized ? BLANK : Color{ 255, 255, 255, 24 }
            );

            render(win_rect);

            handle_input_tab_navigation();
            const Rectangle drag_bounds = is_card ? win_rect : compute_header_bounds(win_rect, s);
            handle_window_drag(drag_bounds, maximized);

            if (modal) modal->render_overlay(win_rect);

            if (is_card) {
                if (fabsf(win_rect.height - cached_card_h) > 1.0f) {
                    cached_card_h = win_rect.height;
                    const int target_w = static_cast<int>(roundf(win_rect.width + shadow_pad * 2.0f));
                    const int target_h = static_cast<int>(roundf(win_rect.height + shadow_pad * 2.0f));
                    if (!detail::is_app_maximized()) {
                        detail::set_app_window_size(target_w, target_h);
                    }
                }
            }

            for (auto& draw_fn : g_ctx.deferred_overlays) draw_fn();
            g_ctx.deferred_overlays.clear();

            detail::end_ui_blend();
            if (using_pop_pass) detail::end_pop_pass(center, pop_alpha, pop_scale);
            detail::end_ui_frame();

            if (maximized) pop_style_var();
            g_ctx.content_alpha = 1.0f;
            end_frame();
            on_close_requested = {};
        }

    private:
        callback_t on_close_requested;

        float resolve_topbar_gap(float s) const {
            if (options.topbar_gap >= 0.0f) return options.topbar_gap * s;
            return (options.mode == WindowMode::Card ? 20.0f : 12.0f) * s;
        }

        float measure_topbar_height(float inner_w, float s) const {
            if (options.topbar_height > 0.0f) return options.topbar_height * s;
            float h = options.show_traffic_lights ? traffic_lights.measure().height : 0.0f;
            if (topbar) {
                const float lights_w = options.show_traffic_lights ? (traffic_lights.measure().width + 16.0f * s) : 0.0f;
                h = std::max(h, topbar->measure(std::max(0.0f, inner_w - lights_w), 100.0f * s).height);
            }
            return h;
        }

        Rectangle compute_header_bounds(Rectangle bounds, float s) const {
            const float pad = options.padding * s;
            const float inner_w = std::max(1.0f, bounds.width - pad * 2.0f);
            const float topbar_h = measure_topbar_height(inner_w, s);
            const bool has_topbar = static_cast<bool>(topbar) || options.show_traffic_lights;
            if (!has_topbar) return { 0.0f, 0.0f, 0.0f, 0.0f };
            const bool explicit_topbar = (options.topbar_height > 0.0f);
            const float topbar_top = explicit_topbar ? bounds.y : (bounds.y + pad);
            return { bounds.x, bounds.y, bounds.width, (topbar_top - bounds.y) + topbar_h };
        }
    };

    // ------------------------------------------------------------------
    // Application
    // ------------------------------------------------------------------

    struct AppOptions {
        float dpi_scale_mul = 1.20f;
        std::string regular_font_path = "Regular.ttf";
        std::string bold_font_path = "Bold.ttf";
        std::string icon_font_path = "Lucide.ttf";
        float regular_font_weight = 0.80f;
        float icon_font_weight = 0.0f;
        bool limit_fps_to_hz = true;
        // False caches the floating frame around an opaque GPU-rendered interior.
        // True uses the full per-pixel presenter for translucent interiors.
        bool layered_window = true;
    };

    struct App {
        std::string title;
        Colors colors;
        Transition transition_mode = Transition::PopInPopOut;
        AppOptions options;
        float dpi_scale = 1.0f;

        explicit App(std::string app_title, Colors app_colors = {},
            Transition transition = Transition::PopInPopOut, AppOptions app_options = {})
            : title(std::move(app_title)),
            colors(std::move(app_colors)),
            transition_mode(transition),
            options(std::move(app_options)) {
            detail::enable_dpi_awareness();

#if defined(_WIN32)
            SetConfigFlags(FLAG_WINDOW_UNDECORATED |
                (options.layered_window ? FLAG_WINDOW_HIDDEN : FLAG_WINDOW_RESIZABLE));
#elif defined(__APPLE__)
            SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT | FLAG_WINDOW_HIGHDPI | FLAG_VSYNC_HINT);
#else
            SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT | FLAG_VSYNC_HINT);
#endif

            InitWindow(800, 1000, title.c_str());
            SetExitKey(KEY_NULL);

#ifdef _WIN32
            if (options.limit_fps_to_hz)
            {
                const int hz = GetMonitorRefreshRate(GetCurrentMonitor());
                SetTargetFPS(hz > 0 ? hz : 60);
            }
            else
            {
                SetTargetFPS(0);
            }
#else
            SetTargetFPS(0);
#endif

            if (!detail::init(options.layered_window)) {
                CloseWindow();
                return;
            }
            detail::set_app_window_title(title);

            dpi_scale = detail::get_ui_scale() * options.dpi_scale_mul;
            font_regular = detail::load_ui_font(options.regular_font_path.c_str(), 16.0f * dpi_scale, options.regular_font_weight);
            font_super_regular = detail::load_ui_font(options.regular_font_path.c_str(), 20.0f * dpi_scale);
            font_regular_bold = detail::load_ui_font(options.bold_font_path.c_str(), 16.0f * dpi_scale);
            font_super_regular_bold = detail::load_ui_font(options.bold_font_path.c_str(), 20.0f * dpi_scale);
            font_title = detail::load_ui_font(options.bold_font_path.c_str(), 24.0f * dpi_scale);
            font_super_title = detail::load_ui_font(options.bold_font_path.c_str(), 28.0f * dpi_scale);
            detail::load_icon_font_source(options.icon_font_path.c_str());

            apply_theme(colors, dpi_scale);
            g_ctx.dpi_scale = dpi_scale;
            g_ctx.default_font_size = font_regular.pt_size;
            g_ctx.icon_font_weight = options.icon_font_weight;
            g_ctx.fonts = FontSet{
                &font_regular,
                &font_super_regular,
                &font_regular_bold,
                &font_super_regular_bold,
                &font_title,
                &font_super_title
            };

            initialized = true;
        }

        App(const App&) = delete;
        App& operator=(const App&) = delete;
        App(App&&) = delete;
        App& operator=(App&&) = delete;

        ~App() {
            if (!initialized) return;
            detail::unload_ui_font(font_regular);
            detail::unload_ui_font(font_super_regular);
            detail::unload_ui_font(font_regular_bold);
            detail::unload_ui_font(font_super_regular_bold);
            detail::unload_ui_font(font_title);
            detail::unload_ui_font(font_super_title);
            detail::unload_icon_font_source();
            detail::shutdown();
            CloseWindow();
        }

        template <typename T>
        void add_state(const std::string& name, T&& window) {
            using BaseT = std::remove_cvref_t<T>;
            static_assert(std::is_base_of_v<Window, BaseT>, "App state must be a qui::Window");

            StateEntry entry;
            if constexpr (std::is_lvalue_reference_v<T>) {
                entry.ptr = &window;
            }
            else {
                entry.owned = std::make_unique<BaseT>(std::forward<T>(window));
                entry.ptr = entry.owned.get();
            }
            if (first_state_name.empty()) first_state_name = name;
            states[name] = std::move(entry);
        }

        void swap_state(const std::string& name) {
            if (states.find(name) == states.end()) return;
            scene_transition.switch_to(name, transition_mode);
        }

        void error_popup(Label message, Label modal_title = "Error") {
            modal.show(std::move(message), std::move(modal_title));
        }

        void request_close() {
            running = false;
        }

        const std::string& current_state() const {
            return scene_transition.current();
        }

        int run(const std::string& initial_state = "") {
            if (!initialized) return 1;
            const std::string start_name = initial_state.empty() ? first_state_name : initial_state;
            auto start_it = states.find(start_name);
            if (start_it == states.end() || !start_it->second.ptr) return 1;

            resize_window_for_state(*start_it->second.ptr);
            scene_transition.show(start_name);
            if (transition_mode == Transition::None) {
                scene_transition.update(0.0f, Transition::None);
            }

            running = true;
            while (running && !detail::should_close_app()) {
                scene_transition.update(GetFrameTime(), transition_mode);
                if (scene_transition.consume_just_swapped()) {
                    auto it = states.find(scene_transition.current());
                    if (it != states.end() && it->second.ptr) {
                        resize_window_for_state(*it->second.ptr);
                    }
                }

                BeginDrawing();
                ClearBackground(BLANK);

                auto it = states.find(scene_transition.current());
                if (it != states.end() && it->second.ptr) {
                    it->second.ptr->render_frame(
                        scene_transition.alpha(),
                        scene_transition.scale(),
                        scene_transition.content_alpha(),
                        &modal,
                        [this]() { request_close(); }
                    );
                }

                EndDrawing();
            }

            return 0;
        }

    private:
        struct StateEntry {
            Window* ptr = nullptr;
            std::unique_ptr<Window> owned;
        };

        bool initialized = false;
        bool running = false;

        detail::UiFont font_regular = {};
        detail::UiFont font_super_regular = {};
        detail::UiFont font_regular_bold = {};
        detail::UiFont font_super_regular_bold = {};
        detail::UiFont font_title = {};
        detail::UiFont font_super_title = {};

        std::unordered_map<std::string, StateEntry> states;
        std::string first_state_name;
        SceneTransition scene_transition;
        NoticeModal modal;

        void resize_window_for_state(Window& win) {
            if (detail::is_app_maximized()) detail::restore_app_window();

            if (win.options.mode == WindowMode::Panel) {
                detail::fit_window_to_monitor_work_area(static_cast<int>(48.0f * dpi_scale));
            }
            else {
                const float shadow_pad = 76.0f * dpi_scale;
                const LayoutSize sz = win.measure(win.options.width * dpi_scale, 0.0f);
                const float card_h = (win.cached_card_h > 0.0f) ? win.cached_card_h : sz.height;
                const int login_w = static_cast<int>(roundf(sz.width + shadow_pad));
                const int login_h = static_cast<int>(roundf(card_h + shadow_pad));
                detail::center_window_on_current_monitor(login_w, login_h);
            }
        }
    };

} // namespace qui

// ------------------------------------------------------------------
// Backend implementation (GLSL SDF + Win32 layered presenter)
// ------------------------------------------------------------------
#ifdef _WIN32
#define Rectangle    W32_Rectangle
#define CloseWindow  W32_CloseWindow
#define ShowCursor   W32_ShowCursor
#define PlaySound    W32_PlaySound
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <GL/gl.h>
#undef Rectangle
#undef CloseWindow
#undef ShowCursor
#undef LoadImage
#undef DrawText
#undef DrawTextEx
#undef PlaySound
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifdef _MSC_VER
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#endif
#endif

namespace qui::detail {

#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    inline constexpr const char* k_sdf_rect_frag = R"(
        #version 100
        precision mediump float;
        varying vec2 fragTexCoord;
        varying vec4 fragColor;
        uniform vec2  uSize;
        uniform vec2  uBoxOffset;
        uniform vec2  uBoxSize;
        uniform float uRadius;
        uniform float uBorderWidth;
        uniform vec4  uFillColor;
        uniform vec4  uBorderColor;
        uniform vec2  uShadowOffset;
        uniform float uShadowSpread;
        uniform vec4  uShadowColor;
        uniform vec4  uRimColor;

        float sdRoundedBox(vec2 p, vec2 halfSize, float r) {
            float rad = clamp(r, 0.0, min(halfSize.x, halfSize.y));
            vec2 q = abs(p) - halfSize + vec2(rad);
            return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rad;
        }
        vec4 over(vec4 fg, vec4 bg) {
            float a = fg.a + bg.a * (1.0 - fg.a);
            vec3 rgb = (a > 0.0001) ? (fg.rgb * fg.a + bg.rgb * bg.a * (1.0 - fg.a)) / a : vec3(0.0);
            return vec4(rgb, a);
        }
        void main() {
            vec2 p = fragTexCoord * uSize;
            vec2 center = uBoxOffset + uBoxSize * 0.5;
            vec2 halfSize = uBoxSize * 0.5;
            float d = sdRoundedBox(p - center, halfSize, uRadius);
            float aa = 0.75;
            vec4 col = vec4(0.0);
            if (uShadowSpread > 0.01 && uShadowColor.a > 0.001) {
                float ds = sdRoundedBox(p - (center + uShadowOffset), halfSize, uRadius);
                float t = clamp(1.0 - max(ds, 0.0) / uShadowSpread, 0.0, 1.0);
                col = vec4(uShadowColor.rgb, pow(t, 2.35) * uShadowColor.a);
            }
            if (uRimColor.a > 0.001) {
                float rimMask = clamp((1.0 - smoothstep(1.0 - aa, 1.0 + aa, d)) * smoothstep(-aa, aa, d), 0.0, 1.0);
                if (rimMask > 0.001) col = over(vec4(uRimColor.rgb, uRimColor.a * rimMask), col);
            }
            float fillMask = 1.0 - smoothstep(-aa, aa, d);
            if (fillMask > 0.001 && uFillColor.a > 0.001) col = over(vec4(uFillColor.rgb, uFillColor.a * fillMask), col);
            if (uBorderWidth > 0.001 && uBorderColor.a > 0.001) {
                float borderMask = clamp((1.0 - smoothstep(-aa, aa, d)) * smoothstep(-uBorderWidth - aa, -uBorderWidth + aa, d), 0.0, 1.0);
                if (borderMask > 0.001) col = over(vec4(uBorderColor.rgb, uBorderColor.a * borderMask), col);
            }
            if (col.a < 0.001) discard;
            gl_FragColor = vec4(col.rgb, col.a * fragColor.a);
        }
    )";
    inline constexpr const char* k_sdf_line_frag = R"(
        #version 100
        precision mediump float;
        varying vec2 fragTexCoord;
        varying vec4 fragColor;
        uniform vec2  uSize;
        uniform vec2  uA;
        uniform vec2  uB;
        uniform float uThickness;
        uniform vec4  uColor;
        void main() {
            vec2 p = fragTexCoord * uSize;
            vec2 pa = p - uA, ba = uB - uA;
            float denom = dot(ba, ba);
            float h = (denom > 0.00001) ? clamp(dot(pa, ba) / denom, 0.0, 1.0) : 0.0;
            float d = length(pa - ba * h) - uThickness * 0.5;
            float alpha = 1.0 - smoothstep(-0.75, 0.75, d);
            if (alpha < 0.001) discard;
            gl_FragColor = vec4(uColor.rgb, uColor.a * alpha * fragColor.a);
        }
    )";
#else
    inline constexpr const char* k_sdf_rect_frag = R"(
        #version 330
        in vec2 fragTexCoord;
        in vec4 fragColor;
        uniform vec2  uSize;
        uniform vec2  uBoxOffset;
        uniform vec2  uBoxSize;
        uniform float uRadius;
        uniform float uBorderWidth;
        uniform vec4  uFillColor;
        uniform vec4  uBorderColor;
        uniform vec2  uShadowOffset;
        uniform float uShadowSpread;
        uniform vec4  uShadowColor;
        uniform vec4  uRimColor;
        out vec4 finalColor;

        float sdRoundedBox(vec2 p, vec2 halfSize, float r) {
            float rad = clamp(r, 0.0, min(halfSize.x, halfSize.y));
            vec2 q = abs(p) - halfSize + vec2(rad);
            return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rad;
        }
        vec4 over(vec4 fg, vec4 bg) {
            float a = fg.a + bg.a * (1.0 - fg.a);
            vec3 rgb = (a > 0.0001) ? (fg.rgb * fg.a + bg.rgb * bg.a * (1.0 - fg.a)) / a : vec3(0.0);
            return vec4(rgb, a);
        }
        void main() {
            vec2 p = fragTexCoord * uSize;
            vec2 center = uBoxOffset + uBoxSize * 0.5;
            vec2 halfSize = uBoxSize * 0.5;
            float d = sdRoundedBox(p - center, halfSize, uRadius);
            float aa = max(length(vec2(dFdx(d), dFdy(d))) * 0.75, 0.001);
            vec4 col = vec4(0.0);
            if (uShadowSpread > 0.01 && uShadowColor.a > 0.001) {
                float ds = sdRoundedBox(p - (center + uShadowOffset), halfSize, uRadius);
                float t = clamp(1.0 - max(ds, 0.0) / uShadowSpread, 0.0, 1.0);
                col = vec4(uShadowColor.rgb, pow(t, 2.35) * uShadowColor.a);
            }
            if (uRimColor.a > 0.001) {
                float rimMask = clamp((1.0 - smoothstep(1.0 - aa, 1.0 + aa, d)) * smoothstep(-aa, aa, d), 0.0, 1.0);
                if (rimMask > 0.001) col = over(vec4(uRimColor.rgb, uRimColor.a * rimMask), col);
            }
            float fillMask = 1.0 - smoothstep(-aa, aa, d);
            if (fillMask > 0.001 && uFillColor.a > 0.001) col = over(vec4(uFillColor.rgb, uFillColor.a * fillMask), col);
            if (uBorderWidth > 0.001 && uBorderColor.a > 0.001) {
                float borderMask = clamp((1.0 - smoothstep(-aa, aa, d)) * smoothstep(-uBorderWidth - aa, -uBorderWidth + aa, d), 0.0, 1.0);
                if (borderMask > 0.001) col = over(vec4(uBorderColor.rgb, uBorderColor.a * borderMask), col);
            }
            if (col.a < 0.001) discard;
            finalColor = vec4(col.rgb, col.a * fragColor.a);
        }
    )";
    inline constexpr const char* k_sdf_line_frag = R"(
        #version 330
        in vec2 fragTexCoord;
        in vec4 fragColor;
        uniform vec2  uSize;
        uniform vec2  uA;
        uniform vec2  uB;
        uniform float uThickness;
        uniform vec4  uColor;
        out vec4 finalColor;
        void main() {
            vec2 p = fragTexCoord * uSize;
            vec2 pa = p - uA, ba = uB - uA;
            float denom = dot(ba, ba);
            float h = (denom > 0.00001) ? clamp(dot(pa, ba) / denom, 0.0, 1.0) : 0.0;
            float d = length(pa - ba * h) - uThickness * 0.5;
            float aa = max(length(vec2(dFdx(d), dFdy(d))) * 0.75, 0.001);
            float alpha = 1.0 - smoothstep(-aa, aa, d);
            if (alpha < 0.001) discard;
            finalColor = vec4(uColor.rgb, uColor.a * alpha * fragColor.a);
        }
    )";
#endif

#ifdef _WIN32
    // Direct mode uses the real GLFW window for the opaque interior. Only the
    // antialiased edge and shadow need a per-pixel alpha surface on Windows.
    struct FrameKey {
        int width, height;
        float x, y, w, h, radius, border, spread, dx, dy;
        int fill, line, shadow;
        bool operator==(const FrameKey&) const = default;
    };

    struct FloatingFrame {
        HWND overlay = nullptr;
        FrameKey key = {};
        bool current = false;
        bool animating = false;
        bool capture = false;
        bool clipped = false;
        POINT position = {};
    };
#endif

    struct BackendState {
        Texture2D white_tex = {};

        Shader rect_shader = {};
        int loc_rect_size = -1, loc_rect_box_offset = -1, loc_rect_box_size = -1;
        int loc_rect_radius = -1, loc_rect_border_w = -1, loc_rect_fill_col = -1;
        int loc_rect_border_col = -1, loc_rect_shadow_off = -1, loc_rect_shadow_spr = -1;
        int loc_rect_shadow_col = -1, loc_rect_rim_col = -1;

        Shader line_shader = {};
        int loc_line_size = -1, loc_line_a = -1, loc_line_b = -1, loc_line_thick = -1, loc_line_color = -1;

        RenderTexture2D pop_rt = {};
        int pop_rt_w = 0, pop_rt_h = 0;
        bool in_pop_rt = false;

        std::vector<Rectangle> scissor_stack;
        bool home_pressed = false;
        bool end_pressed = false;
        bool home_end_force_shift = false;

        std::vector<unsigned char> icon_font_data;
        std::string icon_font_ext = ".ttf";
        std::unordered_map<uint64_t, UiFont> icon_glyph_cache;

#ifdef _WIN32
        RenderTexture2D win_rt = {};
        int win_rt_w = 0, win_rt_h = 0;
        bool in_win_rt = false;

        FloatingFrame frame;
        HWND glfw_hwnd = nullptr;
        HWND layer_hwnd = nullptr;
        bool layer_shown = false;
        bool is_maximized = false;
        bool close_requested = false;
        bool syncing_from_app = false;
        int requested_cursor = MOUSE_CURSOR_DEFAULT;

        HDC mem_dc = nullptr;
        HBITMAP dib_bmp = nullptr;
        HGDIOBJ old_bmp = nullptr;
        void* dib_bits = nullptr;
        int dib_w = 0, dib_h = 0;
#endif
    };

    inline BackendState g_bk;

#ifdef _WIN32
    inline std::wstring utf8_to_wide(const std::string& s) {
        if (s.empty()) return {};
        const int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
        if (needed <= 0) return {};
        std::wstring out(static_cast<size_t>(needed), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), needed);
        return out;
    }

    inline HCURSOR cursor_for_raylib_id(int cursor_id) {
        LPCWSTR name = IDC_ARROW;
        switch (cursor_id) {
        case MOUSE_CURSOR_IBEAM:         name = IDC_IBEAM; break;
        case MOUSE_CURSOR_POINTING_HAND: name = IDC_HAND; break;
        case MOUSE_CURSOR_RESIZE_EW:     name = IDC_SIZEWE; break;
        case MOUSE_CURSOR_RESIZE_NS:     name = IDC_SIZENS; break;
        case MOUSE_CURSOR_RESIZE_NWSE:   name = IDC_SIZENWSE; break;
        case MOUSE_CURSOR_RESIZE_NESW:   name = IDC_SIZENESW; break;
        case MOUSE_CURSOR_RESIZE_ALL:    name = IDC_SIZEALL; break;
        case MOUSE_CURSOR_NOT_ALLOWED:   name = IDC_NO; break;
        default:                         name = IDC_ARROW; break;
        }
        return LoadCursorW(nullptr, name);
    }

    inline LRESULT CALLBACK layer_wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
        switch (msg) {
        case WM_CLOSE:
            g_bk.close_requested = true;
            return 0;
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<LPMINMAXINFO>(lparam);
            HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = { sizeof(mi) };
            GetMonitorInfoW(mon, &mi);
            mmi->ptMaxPosition.x = mi.rcWork.left - mi.rcMonitor.left;
            mmi->ptMaxPosition.y = mi.rcWork.top - mi.rcMonitor.top;
            mmi->ptMaxSize.x = mi.rcWork.right - mi.rcWork.left;
            mmi->ptMaxSize.y = mi.rcWork.bottom - mi.rcWork.top;
            return 0;
        }
        case WM_SIZE:
            if (wparam == SIZE_MAXIMIZED) g_bk.is_maximized = true;
            else if (wparam == SIZE_RESTORED) g_bk.is_maximized = false;
            if (wparam != SIZE_MINIMIZED && g_bk.glfw_hwnd && !g_bk.syncing_from_app) {
                RECT rc = {};
                GetWindowRect(hwnd, &rc);
                SetWindowPos(g_bk.glfw_hwnd, nullptr, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                    SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            }
            return 0;
        case WM_MOVE:
            if (!IsIconic(hwnd) && g_bk.glfw_hwnd && !g_bk.syncing_from_app) {
                RECT rc = {};
                GetWindowRect(hwnd, &rc);
                SetWindowPos(g_bk.glfw_hwnd, nullptr, rc.left, rc.top, 0, 0,
                    SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            }
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lparam) == HTCLIENT) {
                SetCursor(cursor_for_raylib_id(g_bk.requested_cursor));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
            SetFocus(hwnd);
            if (g_bk.glfw_hwnd) SendMessageW(g_bk.glfw_hwnd, msg, wparam, lparam);
            SetCapture(hwnd);
            return 0;
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
            if (GetCapture() == hwnd) ReleaseCapture();
            if (g_bk.glfw_hwnd) SendMessageW(g_bk.glfw_hwnd, msg, wparam, lparam);
            return 0;
        case WM_MOUSEMOVE:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            if (g_bk.glfw_hwnd) SendMessageW(g_bk.glfw_hwnd, msg, wparam, lparam);
            return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (wparam == VK_HOME) {
                g_bk.home_pressed = true;
                if (!(HIWORD(lparam) & KF_EXTENDED) && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
                    g_bk.home_end_force_shift = true;
                }
            }
            else if (wparam == VK_END) {
                g_bk.end_pressed = true;
                if (!(HIWORD(lparam) & KF_EXTENDED) && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
                    g_bk.home_end_force_shift = true;
                }
            }
            if (g_bk.glfw_hwnd) SendMessageW(g_bk.glfw_hwnd, msg, wparam, lparam);
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
        case WM_CHAR:
            if (g_bk.glfw_hwnd) SendMessageW(g_bk.glfw_hwnd, msg, wparam, lparam);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            ValidateRect(hwnd, nullptr);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }

    inline void ensure_win32_dib(int w, int h) {
        if (g_bk.dib_bmp && g_bk.dib_w == w && g_bk.dib_h == h) return;
        if (g_bk.dib_bmp) {
            SelectObject(g_bk.mem_dc, g_bk.old_bmp);
            DeleteObject(g_bk.dib_bmp);
            g_bk.dib_bmp = nullptr;
            g_bk.dib_bits = nullptr;
        }
        if (!g_bk.mem_dc) g_bk.mem_dc = CreateCompatibleDC(nullptr);

        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = w;
        bmi.bmiHeader.biHeight = h;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        g_bk.dib_bmp = CreateDIBSection(g_bk.mem_dc, &bmi, DIB_RGB_COLORS, &g_bk.dib_bits, nullptr, 0);
        g_bk.old_bmp = SelectObject(g_bk.mem_dc, g_bk.dib_bmp);
        g_bk.dib_w = w;
        g_bk.dib_h = h;
    }
#endif

#ifdef _WIN32
    inline void reset_floating_frame() {
        auto& f = g_bk.frame;
        if (f.overlay) DestroyWindow(f.overlay);
        if (f.clipped && g_bk.glfw_hwnd) SetWindowRgn(g_bk.glfw_hwnd, nullptr, TRUE);
        f = {};
    }

    inline void prepare_floating_frame(Rectangle box, bool maximized, bool pop) {
        auto& f = g_bk.frame;
        if (maximized && !pop) {
            if (f.overlay || f.clipped) reset_floating_frame();
            return;
        }
        const float fb = get_fb_scale();
        const auto& sh = g_style.window_shadow;
        const FrameKey key = {
            GetRenderWidth(), GetRenderHeight(), box.x * fb, box.y * fb,
            box.width * fb, box.height * fb, g_style.window_rounding * fb,
            g_style.window_border_size * fb, sh.spread, sh.offset.x, sh.offset.y,
            ColorToInt(g_style.color(ColorSlot::WindowBg).to_color()),
            ColorToInt(g_style.color(ColorSlot::Border).to_color()),
            ColorToInt(sh.effective_color().to_color())
        };
        f.capture = pop || !f.current || !(key == f.key);
        f.animating = pop;
        f.key = key;
    }

    inline void position_floating_frame() {
        auto& f = g_bk.frame;
        if (!f.overlay || IsIconic(g_bk.glfw_hwnd)) return;
        POINT p = {};
        if (ClientToScreen(g_bk.glfw_hwnd, &p) &&
            (p.x != f.position.x || p.y != f.position.y)) {
            if (SetWindowPos(f.overlay, nullptr, p.x, p.y, 0, 0,
                SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER)) f.position = p;
        }
    }

    // Clear exactly the pixels covered by the native window. A positive DIB
    // height means bottom-up rows, matching glReadPixels.
    inline bool cut_out_interior(HRGN region, const FrameKey& k) {
        const DWORD bytes = GetRegionData(region, 0, nullptr);
        if (!bytes) return false;
        std::vector<DWORD> storage((bytes + sizeof(DWORD) - 1) / sizeof(DWORD));
        auto* data = reinterpret_cast<RGNDATA*>(storage.data());
        if (!GetRegionData(region, bytes, data)) return false;
        auto* pixels = static_cast<uint32_t*>(g_bk.dib_bits);
        const auto* rects = reinterpret_cast<const RECT*>(data->Buffer);
        for (DWORD i = 0; i < data->rdh.nCount; ++i) {
            const RECT& r = rects[i];
            for (int y = r.top; y < r.bottom; ++y) {
                auto* row = pixels + size_t(k.height - 1 - y) * k.width;
                std::fill(row + r.left, row + r.right, 0u);
            }
        }
        return true;
    }

    inline bool publish_floating_frame() {
        auto& f = g_bk.frame;
        const auto& k = f.key;
        HWND owner = g_bk.glfw_hwnd;
        if (k.width < 1 || k.height < 1 || !owner) return false;
        if (!f.overlay) {
            f.overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
                WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, owner, nullptr,
                GetModuleHandleW(nullptr), nullptr);
            if (!f.overlay) return false;
        }
        ensure_win32_dib(k.width, k.height);
        if (!g_bk.dib_bits) return false;
        glReadPixels(0, 0, k.width, k.height, GL_BGRA, GL_UNSIGNED_BYTE, g_bk.dib_bits);

        // During the short pop transition the entire surface is translucent.
        // Leave the native window in place with an empty region until it ends.
        const int left = std::max(0, int(ceilf(k.x)) + 2);
        const int top = std::max(0, int(ceilf(k.y)) + 2);
        const int right = std::min(k.width, int(floorf(k.x + k.w)) - 2);
        const int bottom = std::min(k.height, int(floorf(k.y + k.h)) - 2);
        if (left >= right || top >= bottom) return false;
        const int diameter = std::max(1, int(ceilf(2 * k.radius)) - 4);
        HRGN region = f.animating ? CreateRectRgn(0, 0, 0, 0) :
            CreateRoundRectRgn(left, top, right, bottom, diameter, diameter);
        if (!region) return false;
        if (!f.animating && !cut_out_interior(region, k)) {
            DeleteObject(region);
            return false;
        }

        POINT dst = {}, src = {};
        ClientToScreen(owner, &dst);
        SIZE size = { k.width, k.height };
        BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        if (!UpdateLayeredWindow(f.overlay, nullptr, &dst, &size, g_bk.mem_dc, &src,
            0, &blend, ULW_ALPHA) || !SetWindowRgn(owner, region, TRUE)) {
            DeleteObject(region);
            return false;
        }
        // The system owns region after a successful SetWindowRgn.
        f.clipped = true;
        f.position = dst;
        f.current = !f.animating;
        if (!IsWindowVisible(f.overlay)) ShowWindow(f.overlay, SW_SHOWNOACTIVATE);
        return true;
    }
#endif

    inline void color_to_vec4(Color c, float out[4]) {
        out[0] = static_cast<float>(c.r) / 255.0f;
        out[1] = static_cast<float>(c.g) / 255.0f;
        out[2] = static_cast<float>(c.b) / 255.0f;
        out[3] = static_cast<float>(c.a) / 255.0f;
    }

    inline bool init([[maybe_unused]] bool layered_window) {
        Image img = GenImageColor(1, 1, WHITE);
        g_bk.white_tex = LoadTextureFromImage(img);
        UnloadImage(img);
        SetTextureFilter(g_bk.white_tex, TEXTURE_FILTER_POINT);

        g_bk.rect_shader = LoadShaderFromMemory(nullptr, k_sdf_rect_frag);
        g_bk.loc_rect_size = GetShaderLocation(g_bk.rect_shader, "uSize");
        g_bk.loc_rect_box_offset = GetShaderLocation(g_bk.rect_shader, "uBoxOffset");
        g_bk.loc_rect_box_size = GetShaderLocation(g_bk.rect_shader, "uBoxSize");
        g_bk.loc_rect_radius = GetShaderLocation(g_bk.rect_shader, "uRadius");
        g_bk.loc_rect_border_w = GetShaderLocation(g_bk.rect_shader, "uBorderWidth");
        g_bk.loc_rect_fill_col = GetShaderLocation(g_bk.rect_shader, "uFillColor");
        g_bk.loc_rect_border_col = GetShaderLocation(g_bk.rect_shader, "uBorderColor");
        g_bk.loc_rect_shadow_off = GetShaderLocation(g_bk.rect_shader, "uShadowOffset");
        g_bk.loc_rect_shadow_spr = GetShaderLocation(g_bk.rect_shader, "uShadowSpread");
        g_bk.loc_rect_shadow_col = GetShaderLocation(g_bk.rect_shader, "uShadowColor");
        g_bk.loc_rect_rim_col = GetShaderLocation(g_bk.rect_shader, "uRimColor");

        g_bk.line_shader = LoadShaderFromMemory(nullptr, k_sdf_line_frag);
        g_bk.loc_line_size = GetShaderLocation(g_bk.line_shader, "uSize");
        g_bk.loc_line_a = GetShaderLocation(g_bk.line_shader, "uA");
        g_bk.loc_line_b = GetShaderLocation(g_bk.line_shader, "uB");
        g_bk.loc_line_thick = GetShaderLocation(g_bk.line_shader, "uThickness");
        g_bk.loc_line_color = GetShaderLocation(g_bk.line_shader, "uColor");

#ifdef _WIN32
        g_bk.glfw_hwnd = reinterpret_cast<HWND>(GetWindowHandle());
        if (layered_window && g_bk.glfw_hwnd) {
            LONG_PTR ex = GetWindowLongPtrW(g_bk.glfw_hwnd, GWL_EXSTYLE);
            SetWindowLongPtrW(g_bk.glfw_hwnd, GWL_EXSTYLE, (ex & ~WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW);

            HINSTANCE h_inst = GetModuleHandleW(nullptr);
            WNDCLASSEXW wc = {};
            wc.cbSize = sizeof(wc);
            wc.style = CS_DBLCLKS;
            wc.lpfnWndProc = layer_wnd_proc;
            wc.hInstance = h_inst;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.lpszClassName = L"ModernUIKitLayer";
            RegisterClassExW(&wc);

            RECT rc = {};
            GetWindowRect(g_bk.glfw_hwnd, &rc);
            g_bk.layer_hwnd = CreateWindowExW(
                WS_EX_LAYERED | WS_EX_APPWINDOW,
                L"ModernUIKitLayer", L"App",
                WS_POPUP | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
                rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                nullptr, nullptr, h_inst, nullptr
            );
        }
#endif
        return IsShaderValid(g_bk.rect_shader) && IsShaderValid(g_bk.line_shader);
    }

    inline void shutdown() {
#ifdef _WIN32
        reset_floating_frame();
        if (g_bk.layer_hwnd) {
            DestroyWindow(g_bk.layer_hwnd);
            g_bk.layer_hwnd = nullptr;
            UnregisterClassW(L"ModernUIKitLayer", GetModuleHandleW(nullptr));
        }
        if (g_bk.dib_bmp) {
            SelectObject(g_bk.mem_dc, g_bk.old_bmp);
            DeleteObject(g_bk.dib_bmp);
            g_bk.dib_bmp = nullptr;
            g_bk.dib_bits = nullptr;
        }
        if (g_bk.mem_dc) {
            DeleteDC(g_bk.mem_dc);
            g_bk.mem_dc = nullptr;
        }
        if (g_bk.win_rt.id > 0) {
            UnloadRenderTexture(g_bk.win_rt);
            g_bk.win_rt = {};
        }
        g_bk.glfw_hwnd = nullptr;
        g_bk.requested_cursor = MOUSE_CURSOR_DEFAULT;
        g_bk.layer_shown = false;
        g_bk.close_requested = false;
        g_bk.is_maximized = false;
#endif
        if (g_bk.pop_rt.id > 0) {
            UnloadRenderTexture(g_bk.pop_rt);
            g_bk.pop_rt = {};
        }
        unload_icon_font_source();
        UnloadShader(g_bk.rect_shader);
        UnloadShader(g_bk.line_shader);
        UnloadTexture(g_bk.white_tex);
    }

    inline float get_fb_scale() {
        const int sw = std::max(1, GetScreenWidth());
        const int rw = std::max(1, GetRenderWidth());
        return static_cast<float>(rw) / static_cast<float>(sw);
    }

    inline float get_ui_scale() {
        const Vector2 dpi = GetWindowScaleDPI();
        const float fb = get_fb_scale();
        if (fb > 1.05f) return 1.0f;
        return std::max(1.0f, dpi.x);
    }

    inline float get_font_dpi_scale() {
        return get_fb_scale();
    }

    inline void apply_font_weight(Font& f, float weight) {
        if (weight <= 0.001f || f.texture.id == 0) return;
        Image atlas = LoadImageFromTexture(f.texture);
        ImageFormat(&atlas, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        auto* px = static_cast<Color*>(atlas.data);
        const int w = atlas.width;
        const int h = atlas.height;
        std::vector<uint8_t> orig_a(static_cast<size_t>(w * h));
        for (int i = 0; i < w * h; ++i) orig_a[static_cast<size_t>(i)] = px[i].a;

        const float gamma = 1.0f / (1.0f + weight * 0.65f);
        const float dilate = std::clamp(weight * 0.45f, 0.0f, 0.55f);

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const float a = static_cast<float>(orig_a[static_cast<size_t>(y * w + x)]) / 255.0f;
                const float left_a = (x > 0) ? (static_cast<float>(orig_a[static_cast<size_t>(y * w + (x - 1))]) / 255.0f) : 0.0f;
                const float combined = std::min(1.0f, std::max(a, a + left_a * dilate * (1.0f - a)));
                const float boosted = (combined > 0.001f) ? powf(combined, gamma) : 0.0f;
                px[y * w + x] = Color{ 255, 255, 255, static_cast<uint8_t>(std::clamp(boosted * 255.0f + 0.5f, 0.0f, 255.0f)) };
            }
        }

        UnloadTexture(f.texture);
        f.texture = LoadTextureFromImage(atlas);
        UnloadImage(atlas);
    }

    inline UiFont load_ui_font(const char* path, float pt_size, float weight) {
        UiFont out;
        const float fb = get_fb_scale();
        const int px_size = std::max(8, static_cast<int>(roundf(pt_size * fb)));
        out.pt_size = static_cast<float>(px_size) / fb;

        if (FileExists(path)) {
            std::vector<int> cps;
            for (int c = 32; c <= 126; ++c) cps.push_back(c);
            for (int c = 160; c <= 255; ++c) cps.push_back(c);
            cps.push_back(0x2022);

            Font f = LoadFontEx(path, px_size, cps.data(), static_cast<int>(cps.size()));
            if (f.texture.id > 0) {
                apply_font_weight(f, weight);
                SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
                out.font = f;
                out.owns_font = true;
            }
        }
        if (!out.owns_font) {
            out.font = GetFontDefault();
            out.owns_font = false;
        }
        return out;
    }

    inline void unload_ui_font(UiFont& f) {
        if (f.owns_font) {
            UnloadFont(f.font);
            f.owns_font = false;
        }
        f.font = {};
    }

    inline bool load_icon_font_source(const char* path) {
        unload_icon_font_source();
        if (!path || !path[0] || !FileExists(path)) return false;

        int data_size = 0;
        unsigned char* raw = LoadFileData(path, &data_size);
        if (!raw || data_size <= 0) return false;

        g_bk.icon_font_data.assign(raw, raw + data_size);
        UnloadFileData(raw);

        const char* ext = GetFileExtension(path);
        g_bk.icon_font_ext = (ext && ext[0]) ? ext : ".ttf";
        return true;
    }

    inline void unload_icon_font_source() {
        for (auto& kv : g_bk.icon_glyph_cache) {
            unload_ui_font(kv.second);
        }
        g_bk.icon_glyph_cache.clear();
        g_bk.icon_font_data.clear();
    }

    inline const UiFont* get_icon_glyph(uint32_t codepoint, float pt_size, float weight) {
        if (g_bk.icon_font_data.empty() || codepoint == 0) return nullptr;

        const float fb = get_fb_scale();
        const int px_size = std::max(8, static_cast<int>(roundf(pt_size * fb)));
        const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(px_size)) << 32) | codepoint;

        auto it = g_bk.icon_glyph_cache.find(key);
        if (it != g_bk.icon_glyph_cache.end()) {
            return it->second.owns_font ? &it->second : nullptr;
        }

        UiFont entry;
        entry.pt_size = static_cast<float>(px_size) / fb;

        const int cp = static_cast<int>(codepoint);
        Font f = LoadFontFromMemory(
            g_bk.icon_font_ext.c_str(),
            g_bk.icon_font_data.data(),
            static_cast<int>(g_bk.icon_font_data.size()),
            px_size,
            &cp,
            1
        );

        if (f.texture.id > 0 && f.glyphCount > 0 && f.glyphs != nullptr) {
            apply_font_weight(f, weight);
            SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
            entry.font = f;
            entry.owns_font = true;
        }
        else if (f.texture.id > 0) {
            UnloadFont(f);
        }

        auto [inserted, _] = g_bk.icon_glyph_cache.emplace(key, entry);
        return inserted->second.owns_font ? &inserted->second : nullptr;
    }

    inline Vector2 measure_icon_glyph(uint32_t codepoint, float pt_size, float weight, float scale) {
        const UiFont* f = get_icon_glyph(codepoint, pt_size, weight);
        if (!f || f->font.glyphCount <= 0 || !f->font.glyphs || !f->font.recs) {
            const float fallback = pt_size * scale;
            return { fallback, fallback };
        }
        const float draw_size = f->pt_size * scale;
        const float factor = draw_size / static_cast<float>(std::max(1, f->font.baseSize));
        const GlyphInfo& g = f->font.glyphs[0];
        const Rectangle& rec = f->font.recs[0];
        const float w = (g.advanceX > 0)
            ? (static_cast<float>(g.advanceX) * factor)
            : ((static_cast<float>(g.offsetX) + rec.width) * factor);
        return { std::max(0.0f, w), draw_size };
    }

    inline void draw_icon_glyph(uint32_t codepoint, Vector2 pos, float pt_size, Color tint, float weight, float scale) {
        const UiFont* f = get_icon_glyph(codepoint, pt_size, weight);
        if (!f) return;
        const float fb = get_fb_scale();
        const float draw_size = f->pt_size * scale;
        const Vector2 snapped = { roundf(pos.x * fb) / fb, roundf(pos.y * fb) / fb };
        DrawTextCodepoint(f->font, static_cast<int>(codepoint), snapped, draw_size, tint);
    }

    inline Vector2 measure_ui_text(const UiFont& f, const char* text, float font_size, float spacing) {
        return MeasureTextEx(f.font, text ? text : "", font_size, spacing);
    }

    inline void draw_ui_text(const UiFont& f, const char* text, Vector2 pos, float font_size, Color tint, float spacing) {
        if (!text || !text[0]) return;
        const float fb = get_fb_scale();
        const Vector2 snapped = { roundf(pos.x * fb) / fb, roundf(pos.y * fb) / fb };
        DrawTextEx(f.font, text, snapped, font_size, spacing, tint);
    }

    inline Rectangle intersect_rect(Rectangle a, Rectangle b) {
        const float x1 = std::max(a.x, b.x);
        const float y1 = std::max(a.y, b.y);
        const float x2 = std::min(a.x + a.width, b.x + b.width);
        const float y2 = std::min(a.y + a.height, b.y + b.height);
        return { x1, y1, std::max(0.0f, x2 - x1), std::max(0.0f, y2 - y1) };
    }

    inline void apply_physical_scissor(Rectangle logical_rect) {
        rlDrawRenderBatchActive();
        const float fb = get_fb_scale();
        const int sx = static_cast<int>(floorf(logical_rect.x * fb));
        const int sw = std::max(0, static_cast<int>(ceilf((logical_rect.x + logical_rect.width) * fb)) - sx);
        const int target_h = g_bk.in_pop_rt ? g_bk.pop_rt_h :
#ifdef _WIN32
        (g_bk.in_win_rt ? g_bk.win_rt_h : GetRenderHeight());
#else
            GetRenderHeight();
#endif
        const int sy_top = static_cast<int>(floorf(logical_rect.y * fb));
        const int sh = std::max(0, static_cast<int>(ceilf((logical_rect.y + logical_rect.height) * fb)) - sy_top);
        const int gl_y = target_h - (sy_top + sh);
        rlEnableScissorTest();
        rlScissor(sx, gl_y, sw, sh);
    }

    inline std::optional<Rectangle> current_scissor() {
        if (g_bk.scissor_stack.empty()) return std::nullopt;
        return g_bk.scissor_stack.back();
    }

    inline void push_scissor(Rectangle rect) {
        Rectangle clipped = rect;
        if (!g_bk.scissor_stack.empty()) clipped = intersect_rect(g_bk.scissor_stack.back(), rect);
        g_bk.scissor_stack.push_back(clipped);
        apply_physical_scissor(clipped);
    }

    inline void pop_scissor() {
        if (g_bk.scissor_stack.empty()) return;
        g_bk.scissor_stack.pop_back();
        if (g_bk.scissor_stack.empty()) {
            rlDrawRenderBatchActive();
            rlDisableScissorTest();
        }
        else {
            apply_physical_scissor(g_bk.scissor_stack.back());
        }
    }

    inline bool is_point_in_scissor(Vector2 p) {
        if (g_bk.scissor_stack.empty()) return true;
        return CheckCollisionPointRec(p, g_bk.scissor_stack.back());
    }

    inline void draw_sdf_rect(Rectangle box, float radius, Color fill_color,
        float border_width, Color border_color,
        float shadow_spread, Vector2 shadow_offset, Color shadow_color,
        Color rim_color) {
        const float pad_l = (shadow_spread > 0.01f) ? (shadow_spread + std::max(0.0f, -shadow_offset.x) + 2.0f) : 2.0f;
        const float pad_r = (shadow_spread > 0.01f) ? (shadow_spread + std::max(0.0f, shadow_offset.x) + 2.0f) : 2.0f;
        const float pad_t = (shadow_spread > 0.01f) ? (shadow_spread + std::max(0.0f, -shadow_offset.y) + 2.0f) : 2.0f;
        const float pad_b = (shadow_spread > 0.01f) ? (shadow_spread + std::max(0.0f, shadow_offset.y) + 2.0f) : 2.0f;

        const Rectangle quad = { box.x - pad_l, box.y - pad_t, box.width + pad_l + pad_r, box.height + pad_t + pad_b };
        const float size_v[2] = { quad.width, quad.height };
        const float box_off_v[2] = { pad_l, pad_t };
        const float box_size_v[2] = { box.width, box.height };
        const float shadow_off_v[2] = { shadow_offset.x, shadow_offset.y };
        float fill_v[4], border_v[4], shadow_v[4], rim_v[4];
        color_to_vec4(fill_color, fill_v);
        color_to_vec4(border_color, border_v);
        color_to_vec4(shadow_color, shadow_v);
        color_to_vec4(rim_color, rim_v);

        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_size, size_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_box_offset, box_off_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_box_size, box_size_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_radius, &radius, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_border_w, &border_width, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_fill_col, fill_v, SHADER_UNIFORM_VEC4);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_border_col, border_v, SHADER_UNIFORM_VEC4);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_shadow_off, shadow_off_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_shadow_spr, &shadow_spread, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_shadow_col, shadow_v, SHADER_UNIFORM_VEC4);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_rim_col, rim_v, SHADER_UNIFORM_VEC4);

        BeginShaderMode(g_bk.rect_shader);
        DrawTexturePro(g_bk.white_tex, { 0.0f, 0.0f, 1.0f, 1.0f }, quad, { 0.0f, 0.0f }, 0.0f, WHITE);
        EndShaderMode();
    }

    inline void draw_sdf_line(Vector2 a, Vector2 b, float thickness, Color color) {
        const float pad = thickness + 2.0f;
        const float min_x = std::min(a.x, b.x) - pad;
        const float min_y = std::min(a.y, b.y) - pad;
        const float max_x = std::max(a.x, b.x) + pad;
        const float max_y = std::max(a.y, b.y) + pad;
        const Rectangle quad = { min_x, min_y, max_x - min_x, max_y - min_y };

        const float size_v[2] = { quad.width, quad.height };
        const float a_local[2] = { a.x - min_x, a.y - min_y };
        const float b_local[2] = { b.x - min_x, b.y - min_y };
        float col_v[4];
        color_to_vec4(color, col_v);

        SetShaderValue(g_bk.line_shader, g_bk.loc_line_size, size_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.line_shader, g_bk.loc_line_a, a_local, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.line_shader, g_bk.loc_line_b, b_local, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.line_shader, g_bk.loc_line_thick, &thickness, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_bk.line_shader, g_bk.loc_line_color, col_v, SHADER_UNIFORM_VEC4);

        BeginShaderMode(g_bk.line_shader);
        DrawTexturePro(g_bk.white_tex, { 0.0f, 0.0f, 1.0f, 1.0f }, quad, { 0.0f, 0.0f }, 0.0f, WHITE);
        EndShaderMode();
    }

    inline void begin_ui_frame([[maybe_unused]] Rectangle box,
        [[maybe_unused]] bool maximized, [[maybe_unused]] bool pop) {
#ifdef _WIN32
        if (!g_bk.layer_hwnd) {
            prepare_floating_frame(box, maximized, pop);
            if (!g_bk.frame.capture) return;
        }
        const int rw = std::max(1, GetRenderWidth());
        const int rh = std::max(1, GetRenderHeight());
        if (g_bk.win_rt.id == 0 || g_bk.win_rt_w != rw || g_bk.win_rt_h != rh) {
            if (g_bk.win_rt.id > 0) UnloadRenderTexture(g_bk.win_rt);
            g_bk.win_rt = LoadRenderTexture(rw, rh);
            SetTextureFilter(g_bk.win_rt.texture, TEXTURE_FILTER_POINT);
            g_bk.win_rt_w = rw;
            g_bk.win_rt_h = rh;
        }
        BeginTextureMode(g_bk.win_rt);
        ClearBackground(BLANK);
        g_bk.in_win_rt = true;
        const float fb = get_fb_scale();
        if (fabsf(fb - 1.0f) > 0.001f) {
            Camera2D cam = {};
            cam.zoom = fb;
            BeginMode2D(cam);
        }
#endif
    }

    inline void end_ui_frame() {
#ifdef _WIN32
        if (!g_bk.in_win_rt) {
            position_floating_frame();
            return;
        }
        const float fb = get_fb_scale();
        if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
        rlDrawRenderBatchActive();

        if (!g_bk.layer_hwnd) {
            if (!publish_floating_frame()) {
                TraceLog(LOG_WARNING, "QUI: Cannot update transparent frame");
                reset_floating_frame();
            }
            EndTextureMode();
            g_bk.in_win_rt = false;
            if (!g_bk.frame.animating) {
                // Populate the newly exposed interior on this frame, too.
                const auto& tex = g_bk.win_rt.texture;
                DrawTexturePro(tex, { 0, 0, float(tex.width), -float(tex.height) },
                    { 0, 0, float(GetScreenWidth()), float(GetScreenHeight()) }, { 0, 0 }, 0, WHITE);
            }
            return;
        }

        if (g_bk.layer_hwnd && !IsIconic(g_bk.layer_hwnd) && g_bk.win_rt_w > 0 && g_bk.win_rt_h > 0) {
            ensure_win32_dib(g_bk.win_rt_w, g_bk.win_rt_h);
            if (g_bk.dib_bits) {
                glReadPixels(0, 0, g_bk.win_rt_w, g_bk.win_rt_h, GL_BGRA, GL_UNSIGNED_BYTE, g_bk.dib_bits);

                RECT rc = {};
                GetWindowRect(g_bk.layer_hwnd, &rc);
                POINT pt_dst = { rc.left, rc.top };
                POINT pt_src = { 0, 0 };
                SIZE sz = { g_bk.win_rt_w, g_bk.win_rt_h };
                BLENDFUNCTION bf = {};
                bf.BlendOp = AC_SRC_OVER;
                bf.SourceConstantAlpha = 255;
                bf.AlphaFormat = AC_SRC_ALPHA;

                HDC hdc_screen = GetDC(nullptr);
                UpdateLayeredWindow(g_bk.layer_hwnd, hdc_screen, &pt_dst, &sz, g_bk.mem_dc, &pt_src, 0, &bf, ULW_ALPHA);
                ReleaseDC(nullptr, hdc_screen);

                if (!g_bk.layer_shown) {
                    g_bk.layer_shown = true;
                    ShowWindow(g_bk.layer_hwnd, SW_SHOW);
                    SetForegroundWindow(g_bk.layer_hwnd);
                }
            }
        }
        EndTextureMode();
        g_bk.in_win_rt = false;
#endif
    }

    inline void begin_pop_pass() {
#ifdef _WIN32
        if (g_bk.in_win_rt) {
            const float fb = get_fb_scale();
            if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
            EndTextureMode();
            g_bk.in_win_rt = false;
        }
#endif
        const int rw = std::max(1, GetRenderWidth());
        const int rh = std::max(1, GetRenderHeight());
        if (g_bk.pop_rt.id == 0 || g_bk.pop_rt_w != rw || g_bk.pop_rt_h != rh) {
            if (g_bk.pop_rt.id > 0) UnloadRenderTexture(g_bk.pop_rt);
            g_bk.pop_rt = LoadRenderTexture(rw, rh);
            SetTextureFilter(g_bk.pop_rt.texture, TEXTURE_FILTER_BILINEAR);
            g_bk.pop_rt_w = rw;
            g_bk.pop_rt_h = rh;
        }
        BeginTextureMode(g_bk.pop_rt);
        ClearBackground(BLANK);
        g_bk.in_pop_rt = true;

        const float fb = get_fb_scale();
        if (fabsf(fb - 1.0f) > 0.001f) {
            Camera2D cam = {};
            cam.zoom = fb;
            BeginMode2D(cam);
        }
    }

    inline void end_pop_pass(Vector2 center, float alpha, float scale) {
        const float fb = get_fb_scale();
        if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
        EndTextureMode();
        g_bk.in_pop_rt = false;

#ifdef _WIN32
        if (g_bk.layer_hwnd || g_bk.frame.capture) {
            BeginTextureMode(g_bk.win_rt);
            g_bk.in_win_rt = true;
            if (fabsf(fb - 1.0f) > 0.001f) {
                Camera2D cam = {};
                cam.zoom = fb;
                BeginMode2D(cam);
            }
        }
#endif
        if (alpha <= 0.002f) return;

        const float sw = static_cast<float>(GetScreenWidth());
        const float sh = static_cast<float>(GetScreenHeight());
        const Rectangle src = { 0.0f, 0.0f, static_cast<float>(g_bk.pop_rt.texture.width), -static_cast<float>(g_bk.pop_rt.texture.height) };
        const Rectangle dst = {
            center.x - center.x * scale,
            center.y - center.y * scale,
            sw * scale,
            sh * scale
        };

        rlSetBlendFactors(RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM);
        const auto a_byte = static_cast<uint8_t>(std::clamp(alpha * 255.0f, 0.0f, 255.0f));
        DrawTexturePro(g_bk.pop_rt.texture, src, dst, { 0.0f, 0.0f }, 0.0f, Color{ a_byte, a_byte, a_byte, a_byte });
        EndBlendMode();
    }

    inline void begin_ui_blend() {
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    }

    inline void end_ui_blend() {
        EndBlendMode();
    }

    inline Vector2 get_screen_mouse_pos() {
#ifdef _WIN32
        POINT pt = {};
        GetCursorPos(&pt);
        return { static_cast<float>(pt.x), static_cast<float>(pt.y) };
#else
        const Vector2 win = GetWindowPosition();
        const Vector2 m = GetMousePosition();
        const float fb = get_ui_scale();
        return { win.x + m.x * fb, win.y + m.y * fb };
#endif
    }

    inline Vector2 get_app_window_pos() {
#ifdef _WIN32
        if (g_bk.layer_hwnd) {
            RECT rc = {};
            GetWindowRect(g_bk.layer_hwnd, &rc);
            return { static_cast<float>(rc.left), static_cast<float>(rc.top) };
        }
#endif
        return GetWindowPosition();
    }

    inline void set_app_window_pos(int x, int y) {
#ifdef _WIN32
        if (g_bk.layer_hwnd) {
            g_bk.syncing_from_app = true;
            SetWindowPos(g_bk.layer_hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            if (g_bk.glfw_hwnd) {
                SetWindowPos(g_bk.glfw_hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            }
            g_bk.syncing_from_app = false;
            return;
        }
#endif
        SetWindowPosition(x, y);
    }

    inline void set_app_window_size(int logical_w, int logical_h) {
#ifdef _WIN32
        g_bk.syncing_from_app = true;
        SetWindowSize(logical_w, logical_h);
        if (g_bk.layer_hwnd) {
            const float fb = get_fb_scale();
            const int phys_w = static_cast<int>(roundf(static_cast<float>(logical_w) * fb));
            const int phys_h = static_cast<int>(roundf(static_cast<float>(logical_h) * fb));
            SetWindowPos(g_bk.layer_hwnd, nullptr, 0, 0, phys_w, phys_h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        g_bk.syncing_from_app = false;
#else
        SetWindowSize(logical_w, logical_h);
#endif
    }

    inline void set_app_window_title(const std::string& title) {
        SetWindowTitle(title.c_str());
#ifdef _WIN32
        if (g_bk.layer_hwnd) {
            const std::wstring wtitle = utf8_to_wide(title);
            SetWindowTextW(g_bk.layer_hwnd, wtitle.c_str());
        }
#endif
    }

    inline void center_window_on_current_monitor(int logical_w, int logical_h) {
        const float ui_scale = get_ui_scale();
#ifdef _WIN32
        if (g_bk.layer_hwnd) {
            HMONITOR mon = MonitorFromWindow(g_bk.layer_hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = { sizeof(mi) };
            GetMonitorInfoW(mon, &mi);
            const float fb = get_fb_scale();
            const int phys_w = static_cast<int>(roundf(static_cast<float>(logical_w) * fb));
            const int phys_h = static_cast<int>(roundf(static_cast<float>(logical_h) * fb));
            const int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - phys_w) / 2;
            const int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - phys_h) / 2;
            g_bk.syncing_from_app = true;
            SetWindowSize(logical_w, logical_h);
            SetWindowPosition(x, y);
            SetWindowPos(g_bk.layer_hwnd, nullptr, x, y, phys_w, phys_h, SWP_NOZORDER | SWP_NOACTIVATE);
            g_bk.syncing_from_app = false;
            return;
        }
#endif
        const int mon = GetCurrentMonitor();
        const Vector2 mon_pos = GetMonitorPosition(mon);
        const int mon_w = GetMonitorWidth(mon);
        const int mon_h = GetMonitorHeight(mon);
        const int phys_w = static_cast<int>(roundf(static_cast<float>(logical_w) * ui_scale));
        const int phys_h = static_cast<int>(roundf(static_cast<float>(logical_h) * ui_scale));
        const int x = static_cast<int>(roundf(mon_pos.x + static_cast<float>(mon_w - phys_w) * 0.5f));
        const int y = static_cast<int>(roundf(mon_pos.y + static_cast<float>(mon_h - phys_h) * 0.5f));
        SetWindowSize(logical_w, logical_h);
        SetWindowPosition(x, y);
    }

    inline void fit_window_to_monitor_work_area(int inset_logical) {
        const float ui_scale = get_ui_scale();
#ifdef _WIN32
        if (g_bk.layer_hwnd) {
            HMONITOR mon = MonitorFromWindow(g_bk.layer_hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = { sizeof(mi) };
            GetMonitorInfoW(mon, &mi);
            const float fb = get_fb_scale();
            const int inset_phys = static_cast<int>(roundf(static_cast<float>(inset_logical) * fb));
            const int phys_w = std::max(480, static_cast<int>(mi.rcWork.right - mi.rcWork.left) - inset_phys * 2);
            const int phys_h = std::max(340, static_cast<int>(mi.rcWork.bottom - mi.rcWork.top) - inset_phys * 2);
            const int log_w = static_cast<int>(roundf(static_cast<float>(phys_w) / fb));
            const int log_h = static_cast<int>(roundf(static_cast<float>(phys_h) / fb));
            const int x = mi.rcWork.left + inset_phys;
            const int y = mi.rcWork.top + inset_phys;
            g_bk.syncing_from_app = true;
            SetWindowSize(log_w, log_h);
            SetWindowPosition(x, y);
            SetWindowPos(g_bk.layer_hwnd, nullptr, x, y, phys_w, phys_h, SWP_NOZORDER | SWP_NOACTIVATE);
            g_bk.syncing_from_app = false;
            return;
        }
#endif
        const int mon = GetCurrentMonitor();
        const Vector2 mon_pos = GetMonitorPosition(mon);
        const int mon_w = GetMonitorWidth(mon);
        const int mon_h = GetMonitorHeight(mon);
        const int inset_phys = static_cast<int>(roundf(static_cast<float>(inset_logical) * ui_scale));
        const int bottom_safe_phys = static_cast<int>(roundf(44.0f * ui_scale));
        const int target_w = std::max(480, static_cast<int>(roundf(static_cast<float>(mon_w - inset_phys * 2) / ui_scale)));
        const int target_h = std::max(340, static_cast<int>(roundf(static_cast<float>(mon_h - inset_phys * 2 - bottom_safe_phys) / ui_scale)));

        SetWindowSize(target_w, target_h);
        SetWindowPosition(static_cast<int>(roundf(mon_pos.x)) + inset_phys, static_cast<int>(roundf(mon_pos.y)) + inset_phys);
    }

    inline void minimize_app_window() {
#ifdef _WIN32
        if (g_bk.layer_hwnd) {
            ShowWindow(g_bk.layer_hwnd, SW_MINIMIZE);
            return;
        }
#endif
        MinimizeWindow();
    }

    inline void maximize_app_window() {
#ifdef _WIN32
        if (g_bk.layer_hwnd) {
            ShowWindow(g_bk.layer_hwnd, SW_MAXIMIZE);
            return;
        }
#endif
        MaximizeWindow();
    }

    inline void restore_app_window() {
#ifdef _WIN32
        if (g_bk.layer_hwnd) {
            ShowWindow(g_bk.layer_hwnd, SW_RESTORE);
            return;
        }
#endif
        RestoreWindow();
    }

    inline bool is_app_maximized() {
#ifdef _WIN32
        if (g_bk.layer_hwnd) return IsZoomed(g_bk.layer_hwnd) != FALSE || g_bk.is_maximized;
#endif
        return IsWindowState(FLAG_WINDOW_MAXIMIZED);
    }

    inline bool should_close_app() {
#ifdef _WIN32
        if (g_bk.close_requested) return true;
#endif
        return WindowShouldClose();
    }

    inline void apply_mouse_cursor(int cursor) {
#ifdef _WIN32
        if (g_bk.requested_cursor != cursor) {
            g_bk.requested_cursor = cursor;
            if (g_bk.layer_hwnd) SetCursor(cursor_for_raylib_id(cursor));
            else SetMouseCursor(cursor);
        }
#else
        SetMouseCursor(cursor);
#endif
    }

    inline bool is_home_key_pressed() { return g_bk.home_pressed; }
    inline bool is_end_key_pressed() { return g_bk.end_pressed; }
    inline bool is_home_end_shift_forced() { return g_bk.home_end_force_shift; }

    inline bool is_num_lock_on() {
#ifdef _WIN32
        return (GetKeyState(VK_NUMLOCK) & 1) != 0;
#else
        return false;
#endif
    }

    inline void clear_transient_input() {
        g_bk.home_pressed = false;
        g_bk.end_pressed = false;
        g_bk.home_end_force_shift = false;
    }

    inline void enable_dpi_awareness() {
#ifdef _WIN32
        using set_dpi_ctx_fn_t = BOOL(WINAPI*)(HANDLE);
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (!user32) user32 = LoadLibraryW(L"user32.dll");
        if (user32) {
            auto fn = reinterpret_cast<set_dpi_ctx_fn_t>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
            if (fn) fn(reinterpret_cast<HANDLE>(-4));
        }
#endif
    }

} // namespace qui::detail
