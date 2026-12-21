#pragma once

#include "raylib_api.hpp"

namespace qui::detail {

    struct UiFont {
        Font font = {};
        float pt_size = 16.0f;
        bool owns_font = false;
    };

} // namespace qui::detail
