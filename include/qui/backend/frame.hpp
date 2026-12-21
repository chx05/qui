#pragma once

#include "dpi.hpp"
#include "state.hpp"
#include "win32/floating_frame.hpp"
#include "rlgl.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace qui::detail {

    inline void begin_ui_frame([[maybe_unused]] Rectangle box,
        [[maybe_unused]] bool maximized, bool pop) {
        if (!pop && g_bk.pop_rt.id) {
            UnloadRenderTexture(g_bk.pop_rt);
            g_bk.pop_rt = {};
        }
#ifdef _WIN32
        if (!g_bk.layer_hwnd) {
            prepare_floating_frame(box, maximized, pop);
            if (!g_bk.frame.capture) {
                // UpdateLayeredWindow copied the border. The direct path no
                // longer needs either staging surface after the buffer swap.
                if ((g_bk.frame.current || maximized) && g_bk.win_rt.id) {
                    UnloadRenderTexture(g_bk.win_rt);
                    g_bk.win_rt = {};
                    release_win32_dib();
                }
                return;
            }
        }
        const int rw = std::max(1, GetRenderWidth());
        const int rh = std::max(1, GetRenderHeight());
        if (g_bk.win_rt.id == 0 || g_bk.win_rt_w != rw || g_bk.win_rt_h != rh) {
            if (g_bk.win_rt.id > 0) UnloadRenderTexture(g_bk.win_rt);
            g_bk.win_rt = LoadRenderTexture(rw, rh);
            SetTextureFilter(g_bk.win_rt.texture, TEXTURE_FILTER_POINT);
            g_bk.win_rt_w = rw;
            g_bk.win_rt_h = rh;
        }
        BeginTextureMode(g_bk.win_rt);
        ClearBackground(BLANK);
        g_bk.in_win_rt = true;
        const float fb = get_fb_scale();
        if (fabsf(fb - 1.0f) > 0.001f) {
            Camera2D cam = {};
            cam.zoom = fb;
            BeginMode2D(cam);
        }
#endif
    }

    inline void end_ui_frame() {
#ifdef _WIN32
        if (!g_bk.in_win_rt) {
            position_floating_frame();
            return;
        }
        const float fb = get_fb_scale();
        if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
        rlDrawRenderBatchActive();

        if (!g_bk.layer_hwnd) {
            if (!publish_floating_frame()) {
                TraceLog(LOG_WARNING, "QUI: Cannot update transparent frame");
                reset_floating_frame();
            }
            EndTextureMode();
            g_bk.in_win_rt = false;
            if (!g_bk.frame.animating) {
                // Populate the newly exposed interior on this frame, too.
                const auto& tex = g_bk.win_rt.texture;
                DrawTexturePro(tex, { 0, 0, float(tex.width), -float(tex.height) },
                    { 0, 0, float(GetScreenWidth()), float(GetScreenHeight()) }, { 0, 0 }, 0, WHITE);
            }
            return;
        }

        if (g_bk.layer_hwnd && !IsIconic(g_bk.layer_hwnd) && g_bk.win_rt_w > 0 && g_bk.win_rt_h > 0) {
            ensure_win32_dib(g_bk.win_rt_w, g_bk.win_rt_h);
            if (g_bk.dib_bits) {
                glReadPixels(0, 0, g_bk.win_rt_w, g_bk.win_rt_h, GL_BGRA, GL_UNSIGNED_BYTE, g_bk.dib_bits);

                RECT rc = {};
                GetWindowRect(g_bk.layer_hwnd, &rc);
                POINT pt_dst = { rc.left, rc.top };
                POINT pt_src = { 0, 0 };
                SIZE sz = { g_bk.win_rt_w, g_bk.win_rt_h };
                BLENDFUNCTION bf = {};
                bf.BlendOp = AC_SRC_OVER;
                bf.SourceConstantAlpha = 255;
                bf.AlphaFormat = AC_SRC_ALPHA;

                HDC hdc_screen = GetDC(nullptr);
                UpdateLayeredWindow(g_bk.layer_hwnd, hdc_screen, &pt_dst, &sz, g_bk.mem_dc, &pt_src, 0, &bf, ULW_ALPHA);
                ReleaseDC(nullptr, hdc_screen);

                if (!g_bk.layer_shown) {
                    g_bk.layer_shown = true;
                    ShowWindow(g_bk.layer_hwnd, SW_SHOW);
                    SetForegroundWindow(g_bk.layer_hwnd);
                }
            }
        }
        EndTextureMode();
        g_bk.in_win_rt = false;
#endif
    }

    inline void begin_pop_pass() {
#ifdef _WIN32
        if (g_bk.in_win_rt) {
            const float fb = get_fb_scale();
            if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
            EndTextureMode();
            g_bk.in_win_rt = false;
        }
#endif
        const int rw = std::max(1, GetRenderWidth());
        const int rh = std::max(1, GetRenderHeight());
        if (g_bk.pop_rt.id == 0 || g_bk.pop_rt_w != rw || g_bk.pop_rt_h != rh) {
            if (g_bk.pop_rt.id > 0) UnloadRenderTexture(g_bk.pop_rt);
            g_bk.pop_rt = LoadRenderTexture(rw, rh);
            SetTextureFilter(g_bk.pop_rt.texture, TEXTURE_FILTER_BILINEAR);
            g_bk.pop_rt_w = rw;
            g_bk.pop_rt_h = rh;
        }
        BeginTextureMode(g_bk.pop_rt);
        ClearBackground(BLANK);
        g_bk.in_pop_rt = true;

        const float fb = get_fb_scale();
        if (fabsf(fb - 1.0f) > 0.001f) {
            Camera2D cam = {};
            cam.zoom = fb;
            BeginMode2D(cam);
        }
    }

    inline void end_pop_pass(Vector2 center, float alpha, float scale) {
        const float fb = get_fb_scale();
        if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
        EndTextureMode();
        g_bk.in_pop_rt = false;

#ifdef _WIN32
        if (g_bk.layer_hwnd || g_bk.frame.capture) {
            BeginTextureMode(g_bk.win_rt);
            g_bk.in_win_rt = true;
            if (fabsf(fb - 1.0f) > 0.001f) {
                Camera2D cam = {};
                cam.zoom = fb;
                BeginMode2D(cam);
            }
        }
#endif
        if (alpha <= 0.002f) return;

        const float sw = static_cast<float>(GetScreenWidth());
        const float sh = static_cast<float>(GetScreenHeight());
        const Rectangle src = { 0.0f, 0.0f, static_cast<float>(g_bk.pop_rt.texture.width), -static_cast<float>(g_bk.pop_rt.texture.height) };
        const Rectangle dst = {
            center.x - center.x * scale,
            center.y - center.y * scale,
            sw * scale,
            sh * scale
        };

        rlSetBlendFactors(RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM);
        const auto a_byte = static_cast<uint8_t>(std::clamp(alpha * 255.0f, 0.0f, 255.0f));
        DrawTexturePro(g_bk.pop_rt.texture, src, dst, { 0.0f, 0.0f }, 0.0f, Color{ a_byte, a_byte, a_byte, a_byte });
        EndBlendMode();
    }

    inline void begin_ui_blend() {
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    }

    inline void end_ui_blend() {
        EndBlendMode();
    }

} // namespace qui::detail
