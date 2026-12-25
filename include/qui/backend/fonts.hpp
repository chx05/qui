#pragma once
#include "dpi.hpp"
#include "shapes.hpp"
#include "ui_font.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace qui::detail {
    const Glyph& rasterize(const UiFont& font, int cp);

    inline UiFont defer_ui_font(const std::string& path, float pt_size) {
        const float fb = get_fb_scale();
        UiFont out;
        out.pixels = std::max(8, int(std::round(pt_size * fb)));
        out.pt_size = out.pixels / fb;
        out.pending_path = path.empty() ? "Regular.ttf" : path;
        return out;
    }

    inline UiFont load_ui_font(const char* path, float pt_size, float weight = 0) {
        auto font = defer_ui_font(path, pt_size);
        font.weight = weight;
        return font;
    }

    inline void unload_ui_font(UiFont& font) { font = {}; }

    inline const Glyph& glyph(const UiFont& font, int cp) {
        const auto found = font.glyphs.find(cp);
        return found == font.glyphs.end() ? rasterize(font, cp) : found->second;
    }

    inline void draw_glyph(const Glyph& g, Vector2 p, float scale, Color color) {
        const auto& r = g.atlas;
        if (r.width <= 0 || r.height <= 0) return;
        submit({
            {p.x + g.x * scale, p.y + g.y * scale, r.width * scale, r.height * scale},
            {r.x, r.y, r.width, r.height}, {0, 0, 0, 2}, {}, rgba(color), {}, {}, {}
        });
    }

    inline Vector2 snap(Vector2 pos) {
        const float fb = get_fb_scale();
        return {std::round(pos.x * fb) / fb, std::round(pos.y * fb) / fb};
    }

    inline Vector2 layout_text(const UiFont& font, const char* text, float size, float spacing,
        const Vector2* origin, Color color) {
        if (!text || !*text) return {};
        const float scale = size / font.pixels;
        float x = 0, y = 0, widest = 0;
        bool first = true;
        while (*text) {
            int bytes;
            const int cp = GetCodepointNext(text, &bytes);
            text += bytes;
            if (cp == '\n') {
                x = 0;
                y += size + 2;
                first = true;
                continue;
            }
            if (!first) x += spacing;
            first = false;
            const Glyph& g = glyph(font, cp);
            if (origin && cp != ' ' && cp != '\t')
                draw_glyph(g, {origin->x + x, origin->y + y}, scale, color);
            x += g.advance * scale;
            widest = std::max(widest, x);
        }
        return {widest, y + size};
    }

    inline Vector2 measure_ui_text(const UiFont& f, const char* text, float size, float spacing = 0) {
        return layout_text(f, text, size, spacing, nullptr, {});
    }
    inline void draw_ui_text(const UiFont& f, const char* text, Vector2 pos, float size, Color tint, float spacing = 0) {
        pos = snap(pos);
        layout_text(f, text, size, spacing, &pos, tint);
    }
}
