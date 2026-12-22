#pragma once

#include "../core/component.hpp"
#include "../core/types.hpp"

#include <algorithm>
#include <type_traits>
#include <utility>

namespace qui {

    struct AlignedOptions {
        Align align = Align::Start;
        Align align_y = Align::Start;
        bool expand_x = false;
        bool expand_y = false;
    };

    struct Aligned : Component {
        Child child;
        AlignedOptions options;

        explicit Aligned(AlignedOptions opts = {})
            : options(std::move(opts)) {
        }

        template <typename ChildT>
            requires std::is_base_of_v<Component, std::remove_cvref_t<ChildT>>
        Aligned(AlignedOptions opts, ChildT&& item)
            : child(make_child(std::forward<ChildT>(item))), options(std::move(opts)) {
        }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float available_h) override {
            return child ? child->measure(available_w, available_h) : LayoutSize{};
        }

        void render(Rectangle bounds) override {
            if (!child) return;
            const LayoutSize sz = child->measure(bounds.width, bounds.height);
            Rectangle placed{};
            place_axis(bounds.x, bounds.width, sz.width, options.align, child->expands_x(), placed.x, placed.width);
            place_axis(bounds.y, bounds.height, sz.height, options.align_y, child->expands_y(), placed.y, placed.height);
            child->render(placed);
        }

        static void place_axis(float origin, float span, float content_size,
            Align align, bool expand, float& out_pos, float& out_size) {
            out_size = (expand || align == Align::Stretch) ? span : std::min(span, content_size);
            out_pos = origin;
            if (align == Align::Center) out_pos = origin + (span - out_size) * 0.5f;
            else if (align == Align::End) out_pos = origin + (span - out_size);
        }
    };

} // namespace qui
