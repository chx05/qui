#pragma once

#include "dpi.hpp"
#include "fonts.hpp"
#include "state.hpp"
#include "ui_font.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace qui::detail {

    inline void unload_icon_font_source() {
        for (auto& kv : g_bk.icon_glyph_cache) {
            unload_ui_font(kv.second);
        }
        g_bk.icon_glyph_cache.clear();
        g_bk.pending_icon_font_path.clear();
        g_bk.icon_font_data.clear();
    }

    inline bool load_icon_font_source(const char* path) {
        unload_icon_font_source();
        if (!path || !path[0] || !FileExists(path)) return false;

        int data_size = 0;
        unsigned char* raw = LoadFileData(path, &data_size);
        if (!raw || data_size <= 0) return false;

        g_bk.icon_font_data.assign(raw, raw + data_size);
        UnloadFileData(raw);

        const char* ext = GetFileExtension(path);
        g_bk.icon_font_ext = (ext && ext[0]) ? ext : ".ttf";
        return true;
    }

    inline const UiFont* get_icon_glyph(uint32_t codepoint, float pt_size, float weight = 0.0f) {
        if (codepoint == 0) return nullptr;
        if (!g_bk.pending_icon_font_path.empty()) {
            const auto path = std::exchange(g_bk.pending_icon_font_path, {});
            load_icon_font_source(path.c_str());
        }
        if (g_bk.icon_font_data.empty()) return nullptr;

        const float fb = get_fb_scale();
        const int px_size = std::max(8, static_cast<int>(roundf(pt_size * fb)));
        const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(px_size)) << 32) | codepoint;

        auto it = g_bk.icon_glyph_cache.find(key);
        if (it != g_bk.icon_glyph_cache.end()) {
            return it->second.owns_font ? &it->second : nullptr;
        }

        UiFont entry;
        entry.pt_size = static_cast<float>(px_size) / fb;

        const int cp = static_cast<int>(codepoint);
        Font f = LoadFontFromMemory(
            g_bk.icon_font_ext.c_str(),
            g_bk.icon_font_data.data(),
            static_cast<int>(g_bk.icon_font_data.size()),
            px_size,
            &cp,
            1
        );

        if (f.texture.id > 0 && f.glyphCount > 0 && f.glyphs != nullptr) {
            apply_font_weight(f, weight);
            SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
            entry.font = f;
            entry.owns_font = true;
        }
        else if (f.texture.id > 0) {
            UnloadFont(f);
        }

        auto [inserted, _] = g_bk.icon_glyph_cache.emplace(key, entry);
        return inserted->second.owns_font ? &inserted->second : nullptr;
    }

    inline Vector2 measure_icon_glyph(uint32_t codepoint, float pt_size, float weight = 0.0f, float scale = 1.0f) {
        const UiFont* f = get_icon_glyph(codepoint, pt_size, weight);
        if (!f || f->font.glyphCount <= 0 || !f->font.glyphs || !f->font.recs) {
            const float fallback = pt_size * scale;
            return { fallback, fallback };
        }
        const float draw_size = f->pt_size * scale;
        const float factor = draw_size / static_cast<float>(std::max(1, f->font.baseSize));
        const GlyphInfo& g = f->font.glyphs[0];
        const Rectangle& rec = f->font.recs[0];
        const float w = (g.advanceX > 0)
            ? (static_cast<float>(g.advanceX) * factor)
            : ((static_cast<float>(g.offsetX) + rec.width) * factor);
        return { std::max(0.0f, w), draw_size };
    }

    inline void draw_icon_glyph(uint32_t codepoint, Vector2 pos, float pt_size, Color tint, float weight = 0.0f, float scale = 1.0f) {
        const UiFont* f = get_icon_glyph(codepoint, pt_size, weight);
        if (!f) return;
        const float fb = get_fb_scale();
        const float draw_size = f->pt_size * scale;
        const Vector2 snapped = { roundf(pos.x * fb) / fb, roundf(pos.y * fb) / fb };
        DrawTextCodepoint(f->font, static_cast<int>(codepoint), snapped, draw_size, tint);
    }

} // namespace qui::detail
