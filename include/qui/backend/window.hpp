#pragma once

#include "api.hpp"

namespace qui::detail {
    Vector2 get_screen_mouse_pos();
    Vector2 get_app_window_pos();
    void set_app_window_pos(int x, int y);
    void set_app_window_size(int width, int height);
    void center_window_on_current_monitor(int width, int height);
    void fit_window_to_monitor_work_area(int inset);
    void minimize_app_window();
    void maximize_app_window();
    void restore_app_window();
    bool is_app_maximized();
    bool should_close_app();
}
