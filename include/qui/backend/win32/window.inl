#pragma once
#include "api.hpp"
#include "../window.hpp"
#include "../input.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace qui::detail {
    inline HWND hwnd = nullptr;
    inline unsigned high_surrogate = 0;
    inline bool shown = false;

    inline std::wstring utf8_to_wide(const char* text) {
        const int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
        std::wstring result(n, 0);
        if (n) MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), n);
        return result;
    }

    void set_cursor(int id) {
        if (!hwnd) return;
        static constexpr int cursors[] = {32512,32512,32513,32515,32649,32644,32645,32642,32643,32646,32648};
        SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(cursors[id >= 0 && id <= 10 ? id : 0])));
    }

    inline int translate_key(WPARAM vk, LPARAM bits) {
        const bool extended = (HIWORD(bits) & KF_EXTENDED) != 0;
        switch (vk) {
        case VK_RETURN: return extended ? KEY_KP_ENTER : KEY_ENTER;
        case VK_SHIFT: return MapVirtualKeyW((bits >> 16) & 255, MAPVK_VSC_TO_VK_EX) == VK_RSHIFT ? KEY_RIGHT_SHIFT : KEY_LEFT_SHIFT;
        case VK_CONTROL: return extended ? KEY_RIGHT_CONTROL : KEY_LEFT_CONTROL;
        case VK_MENU: return extended ? KEY_RIGHT_ALT : KEY_LEFT_ALT;
        case VK_LWIN: return KEY_LEFT_SUPER;
        case VK_RWIN: return KEY_RIGHT_SUPER;
        case VK_ESCAPE: return KEY_ESCAPE;
        case VK_BACK: return KEY_BACKSPACE;
        case VK_TAB: return KEY_TAB;
        case VK_DELETE: return KEY_DELETE;
        case VK_LEFT: return KEY_LEFT;
        case VK_RIGHT: return KEY_RIGHT;
        case VK_HOME: return KEY_HOME;
        case VK_END: return KEY_END;
        case VK_NUMPAD1: return KEY_KP_1;
        case VK_NUMPAD7: return KEY_KP_7;
        default: return vk >= 'A' && vk <= 'Z' ? int(vk) : -1;
        }
    }

    inline LRESULT CALLBACK window_proc(HWND window, UINT msg, WPARAM w, LPARAM l) {
        switch (msg) {
        case WM_CLOSE: g_bk.close_requested = true; return 0;
        case WM_ERASEBKGND: return 1;
        case WM_GETMINMAXINFO: {
            auto* m = reinterpret_cast<MINMAXINFO*>(l);
            MONITORINFO mi{sizeof(mi)};
            GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &mi);
            m->ptMaxPosition = {mi.rcWork.left - mi.rcMonitor.left, mi.rcWork.top - mi.rcMonitor.top};
            m->ptMaxSize = {mi.rcWork.right - mi.rcWork.left, mi.rcWork.bottom - mi.rcWork.top};
            return 0;
        }
        case WM_NCHITTEST: {
            // DirectComposition presents a rectangular HWND including the transparent shadow.
            POINT p{short(LOWORD(l)), short(HIWORD(l))};
            ScreenToClient(window, &p);
            if (g_bk.client_bounds.width > 0 &&
                !CheckCollisionPointRec({float(p.x), float(p.y)}, g_bk.client_bounds)) return HTTRANSPARENT;
            return HTCLIENT;
        }
        case WM_SETCURSOR:
            if (LOWORD(l) == HTCLIENT) { set_cursor(g_bk.cursor); return TRUE; }
            break;
        case WM_KILLFOCUS:
            g_bk.release_input();
            high_surrogate = 0;
            break;
        case WM_CAPTURECHANGED:
            for (int i = 0; i < 2; ++i) if (g_bk.buttons[i]) g_bk.button(i, false);
            break;
        case WM_LBUTTONDBLCLK: case WM_LBUTTONDOWN:
        case WM_RBUTTONDBLCLK: case WM_RBUTTONDOWN:
            SetCapture(window);
            g_bk.button(msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK, true);
            return 0;
        case WM_LBUTTONUP: case WM_RBUTTONUP:
            g_bk.button(msg == WM_RBUTTONUP, false);
            if (!g_bk.buttons[0] && !g_bk.buttons[1] && GetCapture() == window) ReleaseCapture();
            return 0;
        case WM_MOUSEWHEEL:
            g_bk.wheel += float(GET_WHEEL_DELTA_WPARAM(w)) / WHEEL_DELTA;
            return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
            const bool held = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
            if (held && (w == VK_HOME || w == VK_END) && !(HIWORD(l) & KF_EXTENDED))
                g_bk.shift_home_end = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            g_bk.key(translate_key(w, l), held, (HIWORD(l) & KF_REPEAT) != 0);
            break; // Let DefWindowProc handle system shortcuts, including Alt+F4.
        }
        case WM_CHAR:
            if (w >= 0xd800 && w <= 0xdbff) { high_surrogate = unsigned(w); return 0; }
            if (w >= 0xdc00 && w <= 0xdfff) {
                if (high_surrogate) g_bk.chars.push_back(0x10000 + ((high_surrogate - 0xd800) << 10) + int(w) - 0xdc00);
            } else if (w >= 32) g_bk.chars.push_back(int(w));
            high_surrogate = 0;
            return 0;
        }
        return DefWindowProcW(window, msg, w, l);
    }

    inline void update_dimensions() {
        RECT r{};
        if (!IsIconic(hwnd) && GetClientRect(hwnd, &r) && r.right && r.bottom) {
            g_bk.width = g_bk.fb_width = r.right;
            g_bk.height = g_bk.fb_height = r.bottom;
        }
    }

    inline bool create_window(const char* title) {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        WNDCLASSW cls{};
        cls.lpfnWndProc = window_proc;
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpszClassName = L"QuiSokolWindow";
        if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        hwnd = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP, cls.lpszClassName,
            utf8_to_wide(title).c_str(), WS_POPUP | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
            0, 0, 800, 1000, nullptr, nullptr, cls.hInstance, nullptr);
        if (!hwnd) return false;
        // The undecorated desktop UI uses physical pixels and AppOptions::dpi_scale_mul.
        g_bk.dpi = 1.f;
        update_dimensions();
        return true;
    }

    inline void destroy_window() {
        if (hwnd) DestroyWindow(hwnd);
        UnregisterClassW(L"QuiSokolWindow", GetModuleHandleW(nullptr));
        hwnd = nullptr;
        shown = false;
        high_surrogate = 0;
    }

    inline void poll_events() {
        MSG msg{};
        do {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) g_bk.close_requested = true;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (g_bk.close_requested || !IsIconic(hwnd)) break;
            WaitMessage();
        } while (true);
        POINT pos{};
        GetCursorPos(&pos);
        ScreenToClient(hwnd, &pos);
        g_bk.mouse = {float(pos.x), float(pos.y)};
        g_bk.num_lock = (GetKeyState(VK_NUMLOCK) & 1) != 0;
        update_dimensions();
    }

    Vector2 get_screen_mouse_pos() {
        POINT p{};
        GetCursorPos(&p);
        return {float(p.x), float(p.y)};
    }
    Vector2 get_app_window_pos() {
        RECT r{};
        GetWindowRect(hwnd, &r);
        return {float(r.left), float(r.top)};
    }
    void set_app_window_pos(int x, int y) {
        SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    void set_app_window_size(int w, int h) {
        SetWindowPos(hwnd, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        update_dimensions();
    }
    inline RECT monitor_bounds(bool work) {
        MONITORINFO m{sizeof(m)};
        GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &m);
        return work ? m.rcWork : m.rcMonitor;
    }
    void center_window_on_current_monitor(int w, int h) {
        const RECT r = monitor_bounds(g_bk.layered);
        SetWindowPos(hwnd, nullptr, r.left + (r.right - r.left - w) / 2,
            r.top + (r.bottom - r.top - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
        update_dimensions();
    }
    void fit_window_to_monitor_work_area(int inset) {
        const RECT r = monitor_bounds(g_bk.layered);
        const int bottom = g_bk.layered ? 0 : int(std::round(44 * g_bk.dpi));
        SetWindowPos(hwnd, nullptr, r.left + inset, r.top + inset,
            std::max(480, int(r.right - r.left) - 2 * inset),
            std::max(340, int(r.bottom - r.top) - 2 * inset - bottom), SWP_NOZORDER | SWP_NOACTIVATE);
        update_dimensions();
    }
    void minimize_app_window() { ShowWindow(hwnd, SW_MINIMIZE); }
    void maximize_app_window() { ShowWindow(hwnd, SW_MAXIMIZE); }
    void restore_app_window() { ShowWindow(hwnd, SW_RESTORE); }
    bool is_app_maximized() { return IsZoomed(hwnd) != FALSE; }
}

namespace qui {
    const char* GetClipboardText() {
        if (!OpenClipboard(detail::hwnd)) return nullptr;
        auto& text = detail::g_bk.clipboard;
        text.clear();
        HANDLE handle = GetClipboardData(CF_UNICODETEXT);
        if (auto* data = static_cast<const wchar_t*>(GlobalLock(handle))) {
            const int size = WideCharToMultiByte(CP_UTF8, 0, data, -1, nullptr, 0, nullptr, nullptr);
            text.resize(size);
            WideCharToMultiByte(CP_UTF8, 0, data, -1, text.data(), size, nullptr, nullptr);
            GlobalUnlock(handle);
        }
        CloseClipboard();
        return text.c_str();
    }
    void SetClipboardText(const char* text) {
        const auto wide = detail::utf8_to_wide(text);
        const auto bytes = wide.size() * sizeof(wchar_t);
        HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (!mem) return;
        if (void* data = GlobalLock(mem)) {
            std::memcpy(data, wide.data(), bytes);
            GlobalUnlock(mem);
            if (OpenClipboard(detail::hwnd)) {
                if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, mem)) mem = nullptr;
                CloseClipboard();
            }
        }
        if (mem) GlobalFree(mem);
    }
}
