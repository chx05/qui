#pragma once

#include "../core/component.hpp"
#include "../core/types.hpp"
#include "list.hpp"
#include "spacer.hpp"

#include <type_traits>
#include <utility>

namespace qui {

    struct SplitRowOptions {
        float gap = 8.0f;
        Align align = Align::Center;
        bool expand_x = true;
    };

    struct SplitRow : Component {
        Child left;
        Child right;
        SplitRowOptions options;

        template <typename LeftT, typename RightT>
            requires std::is_base_of_v<Component, std::remove_cvref_t<LeftT>>&&
        std::is_base_of_v<Component, std::remove_cvref_t<RightT>>
            SplitRow(LeftT&& l, RightT&& r, SplitRowOptions opts = {})
            : left(make_child(std::forward<LeftT>(l))),
            right(make_child(std::forward<RightT>(r))),
            options(std::move(opts)) {
        }

        bool expands_x() const override { return options.expand_x; }

        LayoutSize measure(float available_w, float available_h) override {
            HorizontalList row({ .gap = options.gap, .align = options.align, .expand_x = options.expand_x });
            if (left) row.children.push_back(Child(left.get()));
            row.children.push_back(make_child(Spacer::flex()));
            if (right) row.children.push_back(Child(right.get()));
            return row.measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            HorizontalList row({ .gap = options.gap, .align = options.align, .expand_x = options.expand_x });
            if (left) row.children.push_back(Child(left.get()));
            row.children.push_back(make_child(Spacer::flex()));
            if (right) row.children.push_back(Child(right.get()));
            row.render(bounds);
        }
    };

} // namespace qui
