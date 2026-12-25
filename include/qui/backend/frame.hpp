#pragma once
#include "state.hpp"

namespace qui::detail {
    inline void begin_ui_frame(Rectangle client = {}) {
        g_bk.client_bounds = client;
        g_bk.instances.clear();
        g_bk.batches.clear();
        g_bk.scissor_stack.clear();
        g_bk.alpha = g_bk.scale = 1;
    }
    inline void end_pop_pass(Vector2 center, float alpha, float scale) {
        g_bk.center = center;
        g_bk.alpha = alpha;
        g_bk.scale = scale;
    }
    void end_ui_frame();
}
