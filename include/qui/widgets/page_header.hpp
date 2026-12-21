#pragma once

#include "../core/component.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "../layout/list.hpp"
#include "../layout/split_row.hpp"
#include "divider.hpp"
#include "text.hpp"

#include <string>
#include <type_traits>
#include <utility>

namespace qui {

    struct PageHeaderOptions {
        std::string title;
        std::string subtitle;
        bool divider = true;
        float gap = 12.0f;
    };

    struct PageHeader : Component {
        PageHeaderOptions options;
        Child right;

        explicit PageHeader(PageHeaderOptions opts = {})
            : options(std::move(opts)) {
        }

        template <typename RightT>
            requires std::is_base_of_v<Component, std::remove_cvref_t<RightT>>
        PageHeader(PageHeaderOptions opts, RightT&& r)
            : options(std::move(opts)), right(make_child(std::forward<RightT>(r))) {
        }

        bool expands_x() const override { return true; }

        LayoutSize measure(float available_w, float available_h) override {
            BoldText title_text(options.title, { .size = TextSize::SuperTitle });
            Text subtitle_text(options.subtitle, { .profile = Profile::TextDisabled, .size = TextSize::Regular });
            VerticalList heading({ .gap = 4.0f }, title_text);
            if (!options.subtitle.empty()) heading.add(subtitle_text);

            Divider divider;
            VerticalList root({ .gap = options.gap, .align = Align::Stretch });
            if (right) {
                SplitRow top(heading, *right, { .gap = options.gap, .align = Align::Center });
                root.add(top);
                if (options.divider) root.add(divider);
                return root.measure(available_w, available_h);
            }
            root.add(heading);
            if (options.divider) root.add(divider);
            return root.measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            BoldText title_text(options.title, { .size = TextSize::SuperTitle });
            Text subtitle_text(options.subtitle, { .profile = Profile::TextDisabled, .size = TextSize::Regular });
            VerticalList heading({ .gap = 4.0f }, title_text);
            if (!options.subtitle.empty()) heading.add(subtitle_text);

            Divider divider;
            VerticalList root({ .gap = options.gap, .align = Align::Stretch });
            if (right) {
                SplitRow top(heading, *right, { .gap = options.gap, .align = Align::Center });
                root.add(top);
                if (options.divider) root.add(divider);
                root.render(bounds);
                return;
            }
            root.add(heading);
            if (options.divider) root.add(divider);
            root.render(bounds);
        }
    };

} // namespace qui
