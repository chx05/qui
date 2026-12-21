#pragma once

#include "win32/api.hpp"

#include <algorithm>

namespace qui::detail {

    inline float get_fb_scale() {
        const int sw = std::max(1, GetScreenWidth());
        const int rw = std::max(1, GetRenderWidth());
        return static_cast<float>(rw) / static_cast<float>(sw);
    }

    inline float get_ui_scale() {
        const Vector2 dpi = GetWindowScaleDPI();
        const float fb = get_fb_scale();
        if (fb > 1.05f) return 1.0f;
        return std::max(1.0f, dpi.x);
    }

    inline float get_font_dpi_scale() {
        return get_fb_scale();
    }

    inline void enable_dpi_awareness() {
#ifdef _WIN32
        using set_dpi_ctx_fn_t = BOOL(WINAPI*)(HANDLE);
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (!user32) user32 = LoadLibraryW(L"user32.dll");
        if (user32) {
            auto fn = reinterpret_cast<set_dpi_ctx_fn_t>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
            if (fn) fn(reinterpret_cast<HANDLE>(-4));
        }
#endif
    }

} // namespace qui::detail
