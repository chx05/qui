#pragma once
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include "window.hpp"
#include "input.hpp"
#include <algorithm>

namespace qui::detail {
    inline constexpr auto surface_format = SG_PIXELFORMAT_RGBA8;
    inline GLFWwindow* window = nullptr;
    inline GLFWcursor* cursors[11]{};

    inline void update_dimensions() {
        int w, h, fw, fh;
        glfwGetWindowSize(window, &w, &h);
        glfwGetFramebufferSize(window, &fw, &fh);
        if (w && h && fw && fh) {
            g_bk.width = w;
            g_bk.height = h;
            g_bk.fb_width = fw;
            g_bk.fb_height = fh;
        }
    }
    inline bool create_window(const char* title) {
        if (glfwPlatformSupported(GLFW_PLATFORM_X11)) glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
        if (!glfwInit()) return false;
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
        glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        glfwWindowHint(GLFW_DEPTH_BITS, 0);
        glfwWindowHint(GLFW_STENCIL_BITS, 0);
        window = glfwCreateWindow(800, 1000, title, nullptr, nullptr);
        if (!window) return false;
        glfwMakeContextCurrent(window);
        glfwGetWindowContentScale(window, &g_bk.dpi, nullptr);
        update_dimensions();
        glfwSetKeyCallback(window, [](GLFWwindow*, int key, int, int action, int) {
            g_bk.key(key, action != GLFW_RELEASE, action == GLFW_REPEAT);
        });
        glfwSetCharCallback(window, [](GLFWwindow*, unsigned int cp) { g_bk.chars.push_back(int(cp)); });
        glfwSetMouseButtonCallback(window, [](GLFWwindow*, int b, int action, int) {
            g_bk.button(b, action == GLFW_PRESS);
        });
        glfwSetScrollCallback(window, [](GLFWwindow*, double, double delta) { g_bk.wheel += float(delta); });
        glfwSetWindowFocusCallback(window, [](GLFWwindow*, int focused) {
            if (!focused) g_bk.release_input();
        });
        return true;
    }
    inline void destroy_window() {
        for (auto& cursor : cursors) {
            if (cursor) glfwDestroyCursor(cursor);
            cursor = nullptr;
        }
        if (window) glfwDestroyWindow(window);
        window = nullptr;
        glfwTerminate();
    }
    inline void poll_events() {
        glfwPollEvents();
        while (glfwGetWindowAttrib(window, GLFW_ICONIFIED) && !glfwWindowShouldClose(window))
            glfwWaitEvents();
        if (glfwWindowShouldClose(window)) g_bk.close_requested = true;
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        g_bk.mouse = {float(x), float(y)};
        update_dimensions();
    }
    void set_cursor(int id) {
        if (!window) return;
        static constexpr int shapes[] = {GLFW_ARROW_CURSOR, GLFW_ARROW_CURSOR, GLFW_IBEAM_CURSOR,
            GLFW_CROSSHAIR_CURSOR, GLFW_HAND_CURSOR, GLFW_HRESIZE_CURSOR, GLFW_VRESIZE_CURSOR,
            GLFW_RESIZE_NWSE_CURSOR, GLFW_RESIZE_NESW_CURSOR, GLFW_RESIZE_ALL_CURSOR, GLFW_NOT_ALLOWED_CURSOR};
        if (id < 0 || id > 10) id = 0;
        if (!cursors[id]) cursors[id] = glfwCreateStandardCursor(shapes[id]);
        glfwSetCursor(window, cursors[id]);
    }
    Vector2 get_app_window_pos() {
        int x = 0, y = 0;
        glfwGetWindowPos(window, &x, &y);
        return {float(x), float(y)};
    }
    Vector2 get_screen_mouse_pos() {
        auto p = get_app_window_pos();
        return {p.x + g_bk.mouse.x, p.y + g_bk.mouse.y};
    }
    void set_app_window_pos(int x, int y) { glfwSetWindowPos(window, x, y); }
    void set_app_window_size(int w, int h) {
        glfwSetWindowSize(window, w, h);
        update_dimensions();
    }
    inline Rectangle monitor_bounds() {
        const auto p = get_app_window_pos();
        int n = 0;
        auto monitors = glfwGetMonitors(&n);
        auto monitor = glfwGetPrimaryMonitor();
        for (int i = 0; i < n; ++i) {
            int x, y, w, h;
            glfwGetMonitorWorkarea(monitors[i], &x, &y, &w, &h);
            if (CheckCollisionPointRec(p, {float(x), float(y), float(w), float(h)})) monitor = monitors[i];
        }
        int x, y, w, h;
        glfwGetMonitorWorkarea(monitor, &x, &y, &w, &h);
        return {float(x), float(y), float(w), float(h)};
    }
    void center_window_on_current_monitor(int w, int h) {
        auto r = monitor_bounds();
        set_app_window_size(w, h);
        set_app_window_pos(int(r.x + (r.width - w) / 2), int(r.y + (r.height - h) / 2));
    }
    void fit_window_to_monitor_work_area(int inset) {
        auto r = monitor_bounds();
        set_app_window_size(std::max(480, int(r.width) - 2*inset), std::max(340, int(r.height) - 2*inset));
        set_app_window_pos(int(r.x) + inset, int(r.y) + inset);
    }
    void minimize_app_window() { glfwIconifyWindow(window); }
    void maximize_app_window() { glfwMaximizeWindow(window); }
    void restore_app_window() { glfwRestoreWindow(window); }
    bool is_app_maximized() { return glfwGetWindowAttrib(window, GLFW_MAXIMIZED) != 0; }

    struct GlSurface {
        bool shown = false;
        bool create(sg_environment&, bool vsync) { glfwSwapInterval(vsync ? 1 : 0); return true; }
        bool acquire(sg_swapchain&) { return true; }
        bool present() {
            glfwSwapBuffers(window);
            if (!shown) { glfwShowWindow(window); shown = true; }
            return true;
        }
    };
    inline GlSurface surface;
    const char* renderer_name() { return "Sokol / OpenGL"; }
}

namespace qui {
    const char* GetClipboardText() { return glfwGetClipboardString(detail::window); }
    void SetClipboardText(const char* text) { glfwSetClipboardString(detail::window, text); }
}
