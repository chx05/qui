#pragma once

#include "state.hpp"

#include <algorithm>
#include <optional>

namespace qui::detail {

    inline Rectangle intersect_rect(Rectangle a, Rectangle b) {
        const float x1 = std::max(a.x, b.x);
        const float y1 = std::max(a.y, b.y);
        const float x2 = std::min(a.x + a.width, b.x + b.width);
        const float y2 = std::min(a.y + a.height, b.y + b.height);
        return { x1, y1, std::max(0.0f, x2 - x1), std::max(0.0f, y2 - y1) };
    }

    inline std::optional<Rectangle> current_scissor() {
        if (g_bk.scissor_stack.empty()) return std::nullopt;
        return g_bk.scissor_stack.back();
    }

    inline void push_scissor(Rectangle rect) {
        Rectangle clipped = rect;
        if (!g_bk.scissor_stack.empty()) clipped = intersect_rect(g_bk.scissor_stack.back(), rect);
        g_bk.scissor_stack.push_back(clipped);
    }

    inline void pop_scissor() {
        if (g_bk.scissor_stack.empty()) return;
        g_bk.scissor_stack.pop_back();
    }

    inline bool is_point_in_scissor(Vector2 p) {
        if (g_bk.scissor_stack.empty()) return true;
        return CheckCollisionPointRec(p, g_bk.scissor_stack.back());
    }

} // namespace qui::detail
