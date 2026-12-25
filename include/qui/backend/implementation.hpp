#pragma once

// Define QUI_IMPLEMENTATION in exactly one translation unit before including qui.hpp.
#ifdef QUI_IMPLEMENTATION
#include "lifecycle.hpp"
#include "input.hpp"
#include <chrono>
#include <cstdio>

#ifdef _WIN32
#include "win32/api.hpp"
#define SOKOL_D3D11
#else
#define SOKOL_GLCORE
#endif
#define SOKOL_GFX_IMPL
#include "vendor/sokol_gfx.h"
#undef SOKOL_GFX_IMPL

#include "atlas.inl"
#ifdef _WIN32
#include "win32/d3d11.inl"
#else
#include "glfw.inl"
#endif
#include "renderer.inl"

namespace qui::detail {
    using Clock = std::chrono::steady_clock;
    inline Clock::time_point started = Clock::now();
    inline double previous = 0, fps_start = 0;
    inline int frame_count = 0;

    void shutdown() {
        if (sg_isvalid()) sg_shutdown();
        renderer = {};
        surface = {};
        destroy_window();
        g_bk = {};
        atlas = {};
    }

    bool init(const char* title, bool layered_window, bool limit_fps) {
        if (sg_isvalid()) return false;
        g_bk.layered = layered_window;
        sg_desc desc{};
        desc.environment.defaults = {surface_format, SG_PIXELFORMAT_NONE, 1};
        desc.logger.func = [](const char* tag, uint32_t, uint32_t id, const char* text,
            uint32_t, const char*, void*) {
            std::fprintf(stderr, "%s [%u]: %s\n", tag, id, text ? text : "");
        };
        if (!create_window(title) || !surface.create(desc.environment, limit_fps)) {
            std::fprintf(stderr, "QUI: Window or graphics device creation failed\n");
            shutdown();
            return false;
        }
        sg_setup(desc);
        if (!sg_isvalid() || !renderer.setup()) {
            shutdown();
            return false;
        }
        started = Clock::now();
        previous = fps_start = 0;
        frame_count = 0;
        return true;
    }

    bool should_close_app() {
        if (g_bk.close_requested) return true;
        poll_events();
        const double now = GetTime();
        g_bk.frame_time = previous ? float(now - previous) : 0;
        previous = now;
        ++frame_count;
        if (now - fps_start >= 0.5) {
            g_bk.fps = int(frame_count / (now - fps_start) + 0.5);
            frame_count = 0;
            fps_start = now;
        }
        return g_bk.close_requested;
    }
}

namespace qui {
    double GetTime() { return std::chrono::duration<double>(detail::Clock::now() - detail::started).count(); }
    float GetFrameTime() { return detail::g_bk.frame_time; }
    int GetFPS() { return detail::g_bk.fps; }
    int GetScreenWidth() { return detail::g_bk.width; }
    int GetScreenHeight() { return detail::g_bk.height; }
    int GetRenderWidth() { return detail::g_bk.fb_width; }
    int GetRenderHeight() { return detail::g_bk.fb_height; }
    Vector2 GetMousePosition() { return detail::g_bk.mouse; }
    float GetMouseWheelMove() { return detail::g_bk.wheel; }
    bool IsKeyDown(int key) { return detail::g_bk.keys.at(key); }
    bool IsKeyPressed(int key) { return detail::g_bk.pressed.at(key); }
    bool IsKeyPressedRepeat(int key) { return detail::g_bk.repeat.at(key); }
    bool IsMouseButtonDown(MouseButton b) { return detail::g_bk.buttons.at(b); }
    bool IsMouseButtonPressed(MouseButton b) { return detail::g_bk.down.at(b); }
    bool IsMouseButtonReleased(MouseButton b) { return detail::g_bk.up.at(b); }
    int GetCharPressed() {
        auto& b = detail::g_bk;
        return b.next_char < b.chars.size() ? b.chars[b.next_char++] : 0;
    }
}
#endif
