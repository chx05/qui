#pragma once
#include "state.hpp"

namespace qui::detail {
    inline float get_fb_scale() {
        return g_bk.width > 0 ? float(g_bk.fb_width) / g_bk.width : 1.0f;
    }
    inline float get_ui_scale() { return get_fb_scale() > 1.05f ? 1.0f : g_bk.dpi; }
    inline float get_font_dpi_scale() { return g_bk.dpi; }
}
