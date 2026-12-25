#pragma once

#include "api.hpp"
#include <memory>
#include <string>
#include <unordered_map>

namespace qui::detail {
    struct Typeface;
    struct Glyph {
        int advance = 0;
        int x = 0, y = 0;
        Rectangle atlas = {};
    };
    struct UiFont {
        float pt_size = 16;
        int pixels = 16;
        float weight = 0;
        mutable std::string pending_path;
        mutable std::shared_ptr<Typeface> face;
        mutable std::unordered_map<int, Glyph> glyphs;
    };
}
