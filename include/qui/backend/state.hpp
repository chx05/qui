#pragma once

#include "ui_font.hpp"
#include "win32/api.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace qui::detail {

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
        bool interior_hidden = false;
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
        std::string pending_icon_font_path;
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

} // namespace qui::detail
