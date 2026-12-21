#pragma once

#include "../../core/style.hpp"
#include "../dpi.hpp"
#include "../state.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace qui::detail {

#ifdef _WIN32
    inline void release_win32_dib() {
        if (g_bk.dib_bmp) {
            SelectObject(g_bk.mem_dc, g_bk.old_bmp);
            DeleteObject(g_bk.dib_bmp);
            g_bk.dib_bmp = nullptr;
            g_bk.dib_bits = nullptr;
        }
    }

    inline void ensure_win32_dib(int w, int h) {
        if (g_bk.dib_bmp && g_bk.dib_w == w && g_bk.dib_h == h) return;
        release_win32_dib();
        if (!g_bk.mem_dc) g_bk.mem_dc = CreateCompatibleDC(nullptr);

        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = w;
        bmi.bmiHeader.biHeight = h;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        g_bk.dib_bmp = CreateDIBSection(g_bk.mem_dc, &bmi, DIB_RGB_COLORS, &g_bk.dib_bits, nullptr, 0);
        g_bk.old_bmp = SelectObject(g_bk.mem_dc, g_bk.dib_bmp);
        g_bk.dib_w = w;
        g_bk.dib_h = h;
    }

    inline void reset_floating_frame() {
        auto& f = g_bk.frame;
        if (f.overlay) DestroyWindow(f.overlay);
        if (f.clipped && g_bk.glfw_hwnd) SetWindowRgn(g_bk.glfw_hwnd, nullptr, TRUE);
        f = {};
    }

    inline HRGN interior_region(const FrameKey& k) {
        const int left = std::max(0, int(ceilf(k.x)) + 2);
        const int top = std::max(0, int(ceilf(k.y)) + 2);
        const int right = std::min(k.width, int(floorf(k.x + k.w)) - 2);
        const int bottom = std::min(k.height, int(floorf(k.y + k.h)) - 2);
        if (left >= right || top >= bottom) return nullptr;
        const int diameter = std::max(1, int(ceilf(2 * k.radius)) - 4);
        return CreateRoundRectRgn(left, top, right, bottom, diameter, diameter);
    }

    inline void prepare_floating_frame(Rectangle box, bool maximized, bool pop) {
        auto& f = g_bk.frame;
        if (maximized && !pop) {
            if (f.overlay || f.clipped) reset_floating_frame();
            return;
        }
        const float fb = get_fb_scale();
        const auto& sh = g_style.window_shadow;
        const FrameKey key = {
            GetRenderWidth(), GetRenderHeight(), box.x * fb, box.y * fb,
            box.width * fb, box.height * fb, g_style.window_rounding * fb,
            g_style.window_border_size * fb, sh.spread, sh.offset.x, sh.offset.y,
            ColorToInt(g_style.color(ColorSlot::WindowBg).to_color()),
            ColorToInt(g_style.color(ColorSlot::Border).to_color()),
            ColorToInt(sh.effective_color().to_color())
        };
        // Keep the full overlay over the newly exposed OpenGL window until
        // EndDrawing has swapped a real frame into its front buffer.
        const bool reveal = f.interior_hidden && !pop && key == f.key;
        f.capture = pop || !f.current || !(key == f.key);
        f.animating = pop;
        f.key = key;
        if (reveal) {
            if (HRGN region = interior_region(key)) {
                if (SetWindowRgn(g_bk.glfw_hwnd, region, FALSE)) {
                    f.interior_hidden = false;
                    f.capture = false;
                }
                else DeleteObject(region);
            }
        }
    }

    inline void position_floating_frame() {
        auto& f = g_bk.frame;
        if (!f.overlay || IsIconic(g_bk.glfw_hwnd)) return;
        POINT p = {};
        if (ClientToScreen(g_bk.glfw_hwnd, &p) &&
            (p.x != f.position.x || p.y != f.position.y)) {
            if (SetWindowPos(f.overlay, nullptr, p.x, p.y, 0, 0,
                SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER)) f.position = p;
        }
    }

    // Clear exactly the pixels covered by the native window. A positive DIB
    // height means bottom-up rows, matching glReadPixels.
    inline bool cut_out_interior(HRGN region, const FrameKey& k) {
        const DWORD bytes = GetRegionData(region, 0, nullptr);
        if (!bytes) return false;
        std::vector<DWORD> storage((bytes + sizeof(DWORD) - 1) / sizeof(DWORD));
        auto* data = reinterpret_cast<RGNDATA*>(storage.data());
        if (!GetRegionData(region, bytes, data)) return false;
        auto* pixels = static_cast<uint32_t*>(g_bk.dib_bits);
        const auto* rects = reinterpret_cast<const RECT*>(data->Buffer);
        for (DWORD i = 0; i < data->rdh.nCount; ++i) {
            const RECT& r = rects[i];
            for (int y = r.top; y < r.bottom; ++y) {
                auto* row = pixels + size_t(k.height - 1 - y) * k.width;
                std::fill(row + r.left, row + r.right, 0u);
            }
        }
        return true;
    }

    inline bool publish_floating_frame() {
        auto& f = g_bk.frame;
        const auto& k = f.key;
        HWND owner = g_bk.glfw_hwnd;
        if (k.width < 1 || k.height < 1 || !owner) return false;
        if (!f.overlay) {
            f.overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
                WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, owner, nullptr,
                GetModuleHandleW(nullptr), nullptr);
            if (!f.overlay) return false;
        }
        ensure_win32_dib(k.width, k.height);
        if (!g_bk.dib_bits) return false;
        glReadPixels(0, 0, k.width, k.height, GL_BGRA, GL_UNSIGNED_BYTE, g_bk.dib_bits);

        // During the short pop transition the entire surface is translucent.
        // Leave the native window in place with an empty region until it ends.
        HRGN region = nullptr;
        if (!f.animating || !f.interior_hidden) {
            region = f.animating ? CreateRectRgn(0, 0, 0, 0) : interior_region(k);
            if (!region) return false;
            if (!f.animating && !cut_out_interior(region, k)) {
                DeleteObject(region);
                return false;
            }
        }

        POINT dst = {}, src = {};
        ClientToScreen(owner, &dst);
        SIZE size = { k.width, k.height };
        BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        if (!UpdateLayeredWindow(f.overlay, nullptr, &dst, &size, g_bk.mem_dc, &src,
            0, &blend, ULW_ALPHA) || (region && !SetWindowRgn(owner, region, TRUE))) {
            if (region) DeleteObject(region);
            return false;
        }
        // The system owns region after a successful SetWindowRgn.
        f.clipped = true;
        f.interior_hidden = f.animating;
        f.position = dst;
        f.current = !f.animating;
        if (!IsWindowVisible(f.overlay)) ShowWindow(f.overlay, SW_SHOWNOACTIVATE);
        return true;
    }
#endif

} // namespace qui::detail
