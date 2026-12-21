#pragma once

#include "raylib_api.hpp"

#include <string>

namespace qui::detail {

    struct UiFont {
        mutable Font font = {};
        float pt_size = 16.0f;
        mutable bool owns_font = false;
        mutable std::string pending_path;
    };

} // namespace qui::detail
