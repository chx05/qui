#pragma once

#include "state.hpp"

namespace qui::detail {
    void set_cursor(int cursor);
    inline void apply_mouse_cursor(int cursor) {
        if (cursor != g_bk.cursor) {
            g_bk.cursor = cursor;
            set_cursor(cursor);
        }
    }
    inline bool is_home_end_shift_forced() { return g_bk.shift_home_end; }
    inline bool is_num_lock_on() { return g_bk.num_lock; }
    inline void clear_transient_input() { g_bk.clear_events(); }
}
