#pragma once
#include "fonts.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include "vendor/stb_truetype.h"
#undef STB_TRUETYPE_IMPLEMENTATION

namespace qui::detail {
    struct Typeface {
        std::vector<unsigned char> data;
        stbtt_fontinfo info{};
        int ascent = 0;

        bool load(const std::filesystem::path& path) {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if (!file || file.tellg() < 12) return false;
            data.resize(std::size_t(file.tellg()));
            file.seekg(0);
            if (!file.read(reinterpret_cast<char*>(data.data()), data.size())) return false;
            const int start = stbtt_GetFontOffsetForIndex(data.data(), 0);
            if (start < 0 || !stbtt_InitFont(&info, data.data(), start)) return false;
            stbtt_GetFontVMetrics(&info, &ascent, nullptr, nullptr);
            return true;
        }

        bool load_fallback() {
#ifdef _WIN32
            wchar_t dir[MAX_PATH];
            const UINT n = GetWindowsDirectoryW(dir, MAX_PATH);
            return n && n < MAX_PATH && load(std::filesystem::path(dir) / L"Fonts" / L"segoeui.ttf");
#elif defined(__APPLE__)
            return load("/System/Library/Fonts/Supplemental/Arial.ttf");
#else
            return load("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf") ||
                load("/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf");
#endif
        }
    };

    // Coordinates stay in pixels, so growing the atlas never invalidates queued quads.
    struct Atlas {
        int width = 512, height = 256, x = 1, y = 1, row = 0;
        bool dirty = true;
        std::vector<unsigned char> pixels = std::vector<unsigned char>(width * height);

        // Glyph packing starts at (1, 1). Reserve the top-left texel for solid quads.
        Atlas() { pixels[0] = 255; }

        Rectangle insert(const unsigned char* src, int w, int h, float weight) {
            if (!src || w < 1 || h < 1) return {};
            const int extra = weight > 0.001f ? 1 : 0;
            if (w + extra + 2 > width) {
                int next = width;
                while (next < w + extra + 2) next *= 2;
                std::vector<unsigned char> larger(std::size_t(next) * height);
                for (int i = 0; i < height; ++i)
                    std::copy_n(&pixels[i * width], width, &larger[i * next]);
                pixels.swap(larger);
                width = next;
            }
            if (x + w + extra + 1 > width) {
                x = 1;
                y += row + 2;
                row = 0;
            }
            while (y + h + 1 > height) height *= 2;
            pixels.resize(std::size_t(width) * height);
            const float gamma = 1.f / (1.f + weight * 0.65f);
            const float dilate = std::clamp(weight * 0.45f, 0.f, 0.55f);
            for (int j = 0; j < h; ++j) {
                auto* dst = &pixels[(j + y) * width + x];
                if (!extra) std::copy_n(src, w, dst);
                else for (int i = 0; i <= w; ++i) {
                    const float a = i < w ? src[i] / 255.f : 0;
                    const float left = i ? src[i - 1] / 255.f : 0;
                    dst[i] = std::uint8_t(std::pow(a + left * dilate * (1 - a), gamma) * 255 + 0.5f);
                }
                src += w;
            }
            const Rectangle result{float(x), float(y), float(w + extra), float(h)};
            x += w + extra + 2;
            row = std::max(row, h);
            dirty = true;
            return result;
        }
    };
    inline Atlas atlas;

    const Glyph& rasterize(const UiFont& font, int cp) {
        auto& glyph = font.glyphs[cp];
        if (!font.pending_path.empty()) {
            auto [it, inserted] = g_bk.faces.try_emplace(font.pending_path);
            if (inserted) {
                auto face = std::make_shared<Typeface>();
                if (face->load(font.pending_path)) it->second = std::move(face);
                else {
                    std::fprintf(stderr, "QUI: Cannot load font %s\n", font.pending_path.c_str());
                    if (font.pending_path != g_bk.icon_path && face->load_fallback()) it->second = std::move(face);
                }
            }
            font.face = it->second;
            font.pending_path.clear();
        }
        if (!font.face) return glyph;
        const auto* info = &font.face->info;
        int index = stbtt_FindGlyphIndex(info, cp);
        if (!index) index = stbtt_FindGlyphIndex(info, '?');
        const float scale = stbtt_ScaleForPixelHeight(info, float(font.pixels));
        int advance, w, h;
        stbtt_GetGlyphHMetrics(info, index, &advance, nullptr);
        glyph.advance = int(advance * scale);
        auto* mask = stbtt_GetGlyphBitmap(info, scale, scale, index, &w, &h, &glyph.x, &glyph.y);
        glyph.y += int(font.face->ascent * scale);
        glyph.atlas = atlas.insert(mask, w, h, font.weight);
        stbtt_FreeBitmap(mask, nullptr);
        return glyph;
    }
}
