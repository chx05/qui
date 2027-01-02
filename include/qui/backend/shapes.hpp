#pragma once
#include "state.hpp"

#include <algorithm>
#include <cmath>

namespace qui::detail {
    inline Float4 rgba(Color c) {
        return { c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f };
    }

    // Only merge adjacent draws. Overlapping translucent widgets depend on submission order.
    inline void submit(const Instance& item) {
        const auto& clips = g_bk.scissor_stack;
        Rectangle r = clips.empty() ? Rectangle{0, 0, float(g_bk.width), float(g_bk.height)} : clips.back();
        const auto& b = item.bounds;
        if (r.width <= 0 || r.height <= 0 || b[0] >= r.x + r.width || b[1] >= r.y + r.height ||
            b[0] + b[2] <= r.x || b[1] + b[3] <= r.y) return;
        auto& batches = g_bk.batches;
        auto same = [r](const Rectangle& c) {
            return c.x == r.x && c.y == r.y && c.width == r.width && c.height == r.height;
        };
        if (batches.empty() || !same(batches.back().clip))
            batches.push_back({r, int(g_bk.instances.size()), 0});
        ++batches.back().count;
        g_bk.instances.push_back(item);
    }

    inline void draw_sdf_rect(Rectangle box, float radius, Color fill_color,
        float border_width = 0.0f, Color border_color = BLANK,
        float shadow_spread = 0.0f, Vector2 shadow_offset = { 0.0f, 0.0f }, Color shadow_color = BLANK,
        Color rim_color = BLANK) {
        const float pad = shadow_spread > 0.01f ? shadow_spread + 2 : 2;
        const float x = pad + std::max(0.f, -shadow_offset.x);
        const float y = pad + std::max(0.f, -shadow_offset.y);
        const Instance rect{
            {box.x - x, box.y - y, box.width + 2 * pad + std::abs(shadow_offset.x),
                box.height + 2 * pad + std::abs(shadow_offset.y)},
            {x, y, box.width, box.height}, {radius, border_width, shadow_spread, 0},
            {shadow_offset.x, shadow_offset.y}, rgba(fill_color), rgba(border_color),
            rgba(shadow_color), rgba(rim_color)
        };

        // Keep the distance and shadow calculations on the edges. An opaque
        // interior hides the shadow and needs only a constant white mask.
        const float inset = std::max(0.f, border_width) + 2;
        const float side = std::max(inset, radius + 2);
        const float left = std::ceil(box.x + side), right = std::floor(box.x + box.width - side);
        const float top = std::ceil(box.y + inset), bottom = std::floor(box.y + box.height - inset);
        if (fill_color.a != 255 || right <= left || bottom <= top || (right - left) * (bottom - top) < 16384) {
            submit(rect);
            return;
        }

        // Preserve the original box in each strip's local coordinates.
        const auto strip = [&](float x0, float y0, float x1, float y1) {
            Instance edge = rect;
            edge.bounds = {x0, y0, x1 - x0, y1 - y0};
            edge.source[0] = box.x - x0;
            edge.source[1] = box.y - y0;
            submit(edge);
        };
        const auto& b = rect.bounds;
        strip(b[0], b[1], b[0] + b[2], top);
        strip(b[0], bottom, b[0] + b[2], b[1] + b[3]);
        strip(b[0], top, left, bottom);
        strip(right, top, b[0] + b[2], bottom);
        submit({{left, top, right - left, bottom - top}, {0.5f, 0.5f, 0, 0},
            {0, 0, 0, 2}, {}, rect.fill, {}, {}, {}});
    }

    inline void draw_sdf_line(Vector2 a, Vector2 b, float thickness, Color color) {
        const float pad = thickness + 2;
        const float x = std::min(a.x, b.x) - pad, y = std::min(a.y, b.y) - pad;
        submit({
            {x, y, std::abs(b.x - a.x) + 2 * pad, std::abs(b.y - a.y) + 2 * pad},
            {a.x - x, a.y - y, b.x - x, b.y - y},
            {thickness, 0, 0, 1}, {}, rgba(color), {}, {}, {}
        });
    }
}
