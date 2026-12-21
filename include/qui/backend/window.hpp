#pragma once

#include "dpi.hpp"
#include "state.hpp"
#include "win32/window.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace qui::detail {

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

} // namespace qui::detail
