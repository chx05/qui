#pragma once
#include "fonts.hpp"
#include <bit>
#include <cstdint>

namespace qui::detail {
    inline const UiFont& icon_font(float size, float weight) {
        const int px = std::max(8, int(std::round(size * get_fb_scale())));
        const auto key = (std::uint64_t(px) << 32) | std::bit_cast<std::uint32_t>(weight);
        auto [it, inserted] = g_bk.icon_fonts.try_emplace(key);
        if (inserted) it->second = load_ui_font(g_bk.icon_path.c_str(), size, weight);
        return it->second;
    }

    inline Vector2 measure_icon_glyph(uint32_t codepoint, float pt_size, float weight = 0, float scale = 1) {
        if (!codepoint || g_bk.icon_path.empty()) return {pt_size * scale, pt_size * scale};
        const auto& f = icon_font(pt_size, weight);
        const auto& g = glyph(f, int(codepoint));
        const float height = f.pt_size * scale;
        return {g.advance ? g.advance * height / f.pixels : height, height};
    }

    inline void draw_icon_glyph(uint32_t codepoint, Vector2 pos, float pt_size, Color tint, float weight = 0, float scale = 1) {
        if (!codepoint || g_bk.icon_path.empty()) return;
        const auto& f = icon_font(pt_size, weight);
        draw_glyph(glyph(f, int(codepoint)), snap(pos), f.pt_size * scale / f.pixels, tint);
    }
}
