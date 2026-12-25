#pragma once

namespace qui::detail {
    bool init(const char* title, bool layered_window, bool limit_fps);
    void shutdown();
    const char* renderer_name();
}
