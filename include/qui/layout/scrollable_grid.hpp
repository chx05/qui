#pragma once

#include "../core/component.hpp"
#include "grid.hpp"
#include "scroll_view.hpp"

#include <utility>

namespace qui {

    struct ScrollableGrid : Component {
        ScrollView scroll;

        explicit ScrollableGrid(GridOptions opts = {}, float wheel_speed = 48.0f)
            : scroll(Grid(normalize_opts(std::move(opts))), { .wheel_speed = wheel_speed }) {
        }

        bool expands_x() const override { return true; }
        bool expands_y() const override { return true; }

        Grid& grid() { return *static_cast<Grid*>(scroll.content.get()); }
        const Grid& grid() const { return *static_cast<const Grid*>(scroll.content.get()); }

        template <typename T>
        void add(T&& kid) { grid().add(std::forward<T>(kid)); }

        void clear() { grid().clear(); }

        LayoutSize measure(float available_w, float available_h) override {
            return scroll.measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            scroll.render(bounds);
        }

    private:
        static GridOptions normalize_opts(GridOptions opts) {
            opts.expand_x = true;
            if (opts.padding <= 0.0f) opts.padding = 16.0f;
            return opts;
        }
    };

} // namespace qui
