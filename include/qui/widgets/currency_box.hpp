#pragma once

#include "label.hpp"
#include "text_box.hpp"
#include "unit_box.hpp"

#include <charconv>
#include <cstddef>
#include <format>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace qui {

    struct CurrencyBoxOptions {
        unsigned decimal_places = 2;
        bool allow_negative = false;
        std::size_t max_integer_digits = 12;

        // Empty and a lone minus are editable states, but have no numeric value.
        bool accepts(std::string_view text) const {
            if (allow_negative && text.starts_with('-')) text.remove_prefix(1);
            if (text.empty()) return true;
            const auto dot = text.find('.');
            const auto whole = text.substr(0, dot);
            if (whole.empty() || whole.size() > max_integer_digits ||
                whole.find_first_not_of("0123456789") != std::string_view::npos) return false;
            if (dot == std::string_view::npos) return true;
            const auto fraction = text.substr(dot + 1);
            return decimal_places > 0 && fraction.size() <= decimal_places &&
                fraction.find_first_not_of("0123456789") == std::string_view::npos;
        }
    };

    struct CurrencyBox : UnitBox {
        CurrencyBoxOptions format;

        explicit CurrencyBox(Label currency = "$", CurrencyBoxOptions opts = {}, TextBoxOptions input = {})
            : UnitBox(std::move(currency), std::move(input)), format(opts) {}

        bool accepts(std::string_view text) const override {
            return format.accepts(text) && UnitBox::accepts(text);
        }

        bool is_valid() const override { return value().has_value(); }

        std::optional<double> value() const {
            if (content.empty() || !accepts(content)) return std::nullopt;
            double result = 0;
            const char* end = content.data() + content.size();
            const auto parsed = std::from_chars(content.data(), end, result, std::chars_format::fixed);
            if (parsed.ec != std::errc{} || parsed.ptr != end) return std::nullopt;
            return result;
        }

        bool set_value(double amount) {
            auto text = std::format("{:.{}f}", amount, format.decimal_places);
            if (!accepts(text)) return false;
            content = std::move(text);
            cursor = sel_anchor = static_cast<int>(content.size());
            scroll_x = 0.0f;
            return true;
        }
    };

} // namespace qui
