#pragma once

#include "../state.hpp"

#include <cstddef>
#include <string>

namespace qui::detail {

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

#endif

} // namespace qui::detail
