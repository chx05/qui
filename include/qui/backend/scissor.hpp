#pragma once

#include "dpi.hpp"
#include "state.hpp"
#include "rlgl.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace qui::detail {

    inline Rectangle intersect_rect(Rectangle a, Rectangle b) {
        const float x1 = std::max(a.x, b.x);
        const float y1 = std::max(a.y, b.y);
        const float x2 = std::min(a.x + a.width, b.x + b.width);
        const float y2 = std::min(a.y + a.height, b.y + b.height);
        return { x1, y1, std::max(0.0f, x2 - x1), std::max(0.0f, y2 - y1) };
    }

    inline void apply_physical_scissor(Rectangle logical_rect) {
        rlDrawRenderBatchActive();
        const float fb = get_fb_scale();
        const int sx = static_cast<int>(floorf(logical_rect.x * fb));
        const int sw = std::max(0, static_cast<int>(ceilf((logical_rect.x + logical_rect.width) * fb)) - sx);
        const int target_h = g_bk.in_pop_rt ? g_bk.pop_rt_h :
#ifdef _WIN32
        (g_bk.in_win_rt ? g_bk.win_rt_h : GetRenderHeight());
#else
            GetRenderHeight();
#endif
        const int sy_top = static_cast<int>(floorf(logical_rect.y * fb));
        const int sh = std::max(0, static_cast<int>(ceilf((logical_rect.y + logical_rect.height) * fb)) - sy_top);
        const int gl_y = target_h - (sy_top + sh);
        rlEnableScissorTest();
        rlScissor(sx, gl_y, sw, sh);
    }

    inline std::optional<Rectangle> current_scissor() {
        if (g_bk.scissor_stack.empty()) return std::nullopt;
        return g_bk.scissor_stack.back();
    }

    inline void push_scissor(Rectangle rect) {
        Rectangle clipped = rect;
        if (!g_bk.scissor_stack.empty()) clipped = intersect_rect(g_bk.scissor_stack.back(), rect);
        g_bk.scissor_stack.push_back(clipped);
        apply_physical_scissor(clipped);
    }

    inline void pop_scissor() {
        if (g_bk.scissor_stack.empty()) return;
        g_bk.scissor_stack.pop_back();
        if (g_bk.scissor_stack.empty()) {
            rlDrawRenderBatchActive();
            rlDisableScissorTest();
        }
        else {
            apply_physical_scissor(g_bk.scissor_stack.back());
        }
    }

    inline bool is_point_in_scissor(Vector2 p) {
        if (g_bk.scissor_stack.empty()) return true;
        return CheckCollisionPointRec(p, g_bk.scissor_stack.back());
    }

} // namespace qui::detail
