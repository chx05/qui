#pragma once

#include "../core/component.hpp"
#include "../core/context.hpp"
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
        bool wrap = false;
        Align align = Align::Center;
    };

    struct PageHeader : Component {
        PageHeaderOptions options;
        Child right;
        Child below_title;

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
            return layout(available_w, available_h).measure(available_w, available_h);
        }

        void render(Rectangle bounds) override {
            layout(bounds.width, bounds.height).render(bounds);
        }

    private:
        VerticalList layout(float width, float height) {
            VerticalList heading({ .gap = below_title ? 8.0f : 4.0f },
                BoldText(options.title, { .size = TextSize::SuperTitle }));
            if (!options.subtitle.empty())
                heading.add(Text(options.subtitle, { .profile = Profile::TextDisabled, .size = TextSize::Regular }));
            if (below_title) heading.add(*below_title);

            VerticalList root({ .gap = options.gap, .align = Align::Stretch });
            const bool stack = options.wrap && right &&
                heading.measure(width, height).width + right->measure(width, height).width
                    + 2.0f * options.gap * g_ctx.dpi_scale > width;
            if (right && !stack) {
                root.add(SplitRow(std::move(heading), *right, { .gap = options.gap, .align = options.align }));
            }
            else {
                root.add(std::move(heading));
                if (right) root.add(*right);
            }
            if (options.divider) root.add(Divider{});
            return root;
        }
    };

} // namespace qui
