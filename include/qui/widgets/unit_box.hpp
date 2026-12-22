#pragma once

#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"
#include "label.hpp"
#include "text_box.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace qui {

    struct UnitBox : TextBox {
        Label unit;
        bool touched = false;

        explicit UnitBox(Label symbol, TextBoxOptions opts = {})
            : TextBox(std::move(opts)), unit(std::move(symbol)) {}

        LayoutSize measure(float width, float height) override {
            auto size = TextBox::measure(width, height);
            size.height = std::max(size.height, unit.measure().height + 2.0f * g_style.frame_padding.y);
            return size;
        }

        virtual bool accepts(std::string_view text) const {
            return !options.validator || options.validator(text);
        }

        // An editable draft (e.g. a partial date) may still lack a complete value.
        virtual bool is_valid() const { return accepts(content); }

        bool show_error_border() const override {
            return touched && g_ctx.focused_input_id != id && !is_valid();
        }

        void render(Rectangle bounds) override {
            render_input(bounds, &unit, true, [this](std::string_view text) { return accepts(text); });
            if (g_ctx.focused_input_id == id) touched = true;
        }
    };

} // namespace qui
