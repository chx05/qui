#pragma once

#include "icons.hpp"
#include "shaders.hpp"
#include "state.hpp"
#include "win32/floating_frame.hpp"
#include "win32/window.hpp"

namespace qui::detail {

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

} // namespace qui::detail
