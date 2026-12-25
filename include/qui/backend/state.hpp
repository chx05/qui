#pragma once

#include "api.hpp"
#include "ui_font.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace qui::detail {
    using Float4 = std::array<float, 4>;
    struct Instance {
        Float4 bounds, source, params, offset, fill, border, shadow, rim;
    };
    struct Batch {
        Rectangle clip;
        int first, count;
    };
    struct BackendState {
        int width = 0, height = 0, fb_width = 0, fb_height = 0;
        float dpi = 1, frame_time = 0;
        int fps = 0;
        bool layered = true, close_requested = false;
        bool num_lock = false, shift_home_end = false;
        int cursor = MOUSE_CURSOR_DEFAULT;
        Rectangle client_bounds{};
        Vector2 mouse = {};
        float wheel = 0;
        std::array<bool, 349> keys{}, pressed{}, repeat{};
        std::array<bool, 2> buttons{}, down{}, up{};
        std::vector<int> chars;
        std::size_t next_char = 0;
        std::string clipboard;
        std::vector<Rectangle> scissor_stack;
        std::vector<Instance> instances;
        std::vector<Batch> batches;
        Vector2 center{};
        float alpha = 1, scale = 1;
        std::unordered_map<std::string, std::shared_ptr<Typeface>> faces;
        std::unordered_map<std::uint64_t, UiFont> icon_fonts;
        std::string icon_path;

        void key(int code, bool held, bool repeating = false) {
            if (code < 0 || code >= int(keys.size())) return;
            if (held) (repeating ? repeat : pressed)[code] = true;
            keys[code] = held;
        }
        void button(int code, bool held) {
            if (code < 0 || code >= int(buttons.size())) return;
            (held ? down : up)[code] = true;
            buttons[code] = held;
        }
        void release_input() {
            for (int i = 0; i < int(buttons.size()); ++i) if (buttons[i]) button(i, false);
            keys.fill(false);
        }
        void clear_events() {
            pressed.fill(false);
            repeat.fill(false);
            down.fill(false);
            up.fill(false);
            wheel = 0;
            chars.clear();
            next_char = 0;
            shift_home_end = false;
        }
    };
    inline BackendState g_bk;
}
