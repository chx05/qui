#pragma once

#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/types.hpp"
#include "label.hpp"
#include "text_box.hpp"

#include <algorithm>
#include <utility>

namespace qui {

    struct LabeledTextBox : TextBox {
        Label label;
        float label_gap = 6.0f;

        explicit LabeledTextBox(Label label = "", TextBoxOptions opts = {})
            : TextBox(std::move(opts)), label(std::move(label)) {
        }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize label_sz = label.measure(available_w, available_h, TextSize::Regular, false);
            const LayoutSize input_sz = TextBox::measure(available_w, available_h);
            return { std::max(label_sz.width, input_sz.width), label_sz.height + label_gap * s + input_sz.height };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize label_sz = label.measure(bounds.width, bounds.height, TextSize::Regular, false);
            label.render({ bounds.x, bounds.y, bounds.width, label_sz.height });

            const float input_y = bounds.y + label_sz.height + label_gap * s;
            const float input_h = std::max(1.0f, bounds.height - (input_y - bounds.y));
            TextBox::render({ bounds.x, input_y, bounds.width, input_h });
        }
    };

} // namespace qui
