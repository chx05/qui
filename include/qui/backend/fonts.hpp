#pragma once

#include "dpi.hpp"
#include "ui_font.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace qui::detail {

    inline void apply_font_weight(Font& f, float weight) {
        if (weight <= 0.001f || f.texture.id == 0) return;
        Image atlas = LoadImageFromTexture(f.texture);
        ImageFormat(&atlas, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        auto* px = static_cast<Color*>(atlas.data);
        const int w = atlas.width;
        const int h = atlas.height;
        std::vector<uint8_t> orig_a(static_cast<size_t>(w * h));
        for (int i = 0; i < w * h; ++i) orig_a[static_cast<size_t>(i)] = px[i].a;

        const float gamma = 1.0f / (1.0f + weight * 0.65f);
        const float dilate = std::clamp(weight * 0.45f, 0.0f, 0.55f);

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const float a = static_cast<float>(orig_a[static_cast<size_t>(y * w + x)]) / 255.0f;
                const float left_a = (x > 0) ? (static_cast<float>(orig_a[static_cast<size_t>(y * w + (x - 1))]) / 255.0f) : 0.0f;
                const float combined = std::min(1.0f, std::max(a, a + left_a * dilate * (1.0f - a)));
                const float boosted = (combined > 0.001f) ? powf(combined, gamma) : 0.0f;
                px[y * w + x] = Color{ 255, 255, 255, static_cast<uint8_t>(std::clamp(boosted * 255.0f + 0.5f, 0.0f, 255.0f)) };
            }
        }

        UnloadTexture(f.texture);
        f.texture = LoadTextureFromImage(atlas);
        UnloadImage(atlas);
    }

    inline UiFont load_ui_font(const char* path, float pt_size, float weight = 0.0f) {
        UiFont out;
        const float fb = get_fb_scale();
        const int px_size = std::max(8, static_cast<int>(roundf(pt_size * fb)));
        out.pt_size = static_cast<float>(px_size) / fb;

        if (FileExists(path)) {
            std::vector<int> cps;
            for (int c = 32; c <= 126; ++c) cps.push_back(c);
            for (int c = 160; c <= 255; ++c) cps.push_back(c);
            cps.push_back(0x2022);

            Font f = LoadFontEx(path, px_size, cps.data(), static_cast<int>(cps.size()));
            if (f.texture.id > 0 && f.texture.id != GetFontDefault().texture.id) {
                apply_font_weight(f, weight);
                SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
                out.font = f;
                out.owns_font = true;
            }
        }
        if (!out.owns_font) {
            out.font = GetFontDefault();
            out.owns_font = false;
        }
        return out;
    }

    // Layout can query the rounded size without allocating a glyph atlas.
    inline UiFont defer_ui_font(const std::string& path, float pt_size) {
        const float fb = get_fb_scale();
        UiFont out;
        out.pt_size = std::max(8.0f, roundf(pt_size * fb)) / fb;
        out.font = GetFontDefault();
        out.pending_path = path;
        return out;
    }

    inline const Font& resolve_ui_font(const UiFont& f) {
        if (!f.pending_path.empty()) {
            const UiFont loaded = load_ui_font(f.pending_path.c_str(), f.pt_size);
            f.font = loaded.font;
            f.owns_font = loaded.owns_font;
            f.pending_path.clear();
        }
        return f.font;
    }

    inline void unload_ui_font(UiFont& f) {
        f.pending_path.clear();
        if (f.owns_font) {
            UnloadFont(f.font);
            f.owns_font = false;
        }
        f.font = {};
    }

    inline Vector2 measure_ui_text(const UiFont& f, const char* text, float font_size, float spacing = 0.0f) {
        return MeasureTextEx(resolve_ui_font(f), text ? text : "", font_size, spacing);
    }

    inline void draw_ui_text(const UiFont& f, const char* text, Vector2 pos, float font_size, Color tint, float spacing = 0.0f) {
        if (!text || !text[0]) return;
        const float fb = get_fb_scale();
        const Vector2 snapped = { roundf(pos.x * fb) / fb, roundf(pos.y * fb) / fb };
        DrawTextEx(resolve_ui_font(f), text, snapped, font_size, spacing, tint);
    }

} // namespace qui::detail
