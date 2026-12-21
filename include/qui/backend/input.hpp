#pragma once

#include "state.hpp"
#include "win32/window.hpp"

namespace qui::detail {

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

} // namespace qui::detail
