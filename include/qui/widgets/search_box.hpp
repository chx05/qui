#pragma once

#include "../backend/raylib_api.hpp"
#include "../core/types.hpp"
#include "text_box.hpp"

#include <functional>
#include <string>
#include <utility>

namespace qui {

    struct SearchBoxOptions {
        std::string hint = "Search";
        float width = 0.0f;
        icon_codepoint_t leading_icon = 0;
        unsigned debounce_ms = 500;
        bool require_enter = false;
        std::function<void(const std::string&)> on_search;
    };

    struct SearchBox : TextBox {
        unsigned debounce_ms;
        bool require_enter;
        std::function<void(const std::string&)> on_search;

        explicit SearchBox(SearchBoxOptions opts = {})
            : TextBox({ .hint = std::move(opts.hint), .width = opts.width, .leading_icon = opts.leading_icon }),
            debounce_ms(opts.debounce_ms), require_enter(opts.require_enter), on_search(std::move(opts.on_search)) {}

        // content is the editable draft. Only query() is ready to filter with.
        const std::string& query() const { return applied; }

        void update(double now_seconds, bool submitted = false) {
            if (content != draft) {
                draft = content;
                edited_at = now_seconds;
            }
            if (draft == applied) return;
            if (!submitted && (require_enter || now_seconds < edited_at + debounce_ms / 1000.0)) return;
            applied = draft;
            if (on_search) on_search(applied);
        }

        void render(Rectangle bounds) override {
            const bool submitted = render_input(bounds);
            update(GetTime(), submitted);
        }

    private:
        std::string draft, applied;
        double edited_at = 0.0;
    };

} // namespace qui
