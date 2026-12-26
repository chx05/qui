#pragma once

#include "../qui.hpp"
#include "article_card.hpp"
#include "entity_editor.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace demo {
using namespace qui;

struct ArticleNameBox : TextBox {
    bool is_valid() const override {
        return content.find_first_not_of(" \t\r\n") != std::string::npos;
    }
};

struct Ean13Box : UnitBox {
    text_validator_t available;

    Ean13Box() : UnitBox(Text("EAN-13", { .profile = Profile::TextDisabled, .bold = true }),
        { .max_length = 13 }) {}

    static char check_digit(std::string_view prefix) {
        unsigned sum = 0;
        for (std::size_t i = 0; i < prefix.size(); ++i)
            sum += (prefix[i] - '0') * (i % 2 ? 3 : 1);
        return static_cast<char>('0' + (10 - sum % 10) % 10);
    }

    bool accepts(std::string_view text) const override {
        return text.size() <= 13 && text.find_first_not_of("0123456789") == std::string_view::npos
            && UnitBox::accepts(text);
    }

    bool is_valid() const override {
        return content.size() == 13 && accepts(content)
            && content.back() == check_digit(std::string_view(content).substr(0, 12))
            && (!available || available(content));
    }
};

struct QuantityBox : UnitBox {
    QuantityBox() : UnitBox(Text("pcs", { .profile = Profile::TextDisabled, .bold = true })) {}

    bool accepts(std::string_view text) const override {
        return text.find_first_not_of("0123456789") == std::string_view::npos && UnitBox::accepts(text);
    }

    std::optional<unsigned> value() const {
        if (!accepts(content)) return std::nullopt;
        unsigned result = 0;
        const auto end = content.data() + content.size();
        const auto parsed = std::from_chars(content.data(), end, result);
        if (parsed.ec != std::errc{} || parsed.ptr != end) return std::nullopt;
        return result;
    }

    bool is_valid() const override { return value().has_value(); }
};

struct MeasurementBox : UnitBox {
    MeasurementBox(const char* symbol, double initial)
        : UnitBox(Text(symbol, { .profile = Profile::TextDisabled, .bold = true })) {
        // Keep even very small measurements editable without exponent notation.
        char buffer[350];
        const auto text = std::to_chars(buffer, buffer + sizeof(buffer), initial, std::chars_format::fixed);
        if (text.ec == std::errc{}) content.assign(buffer, text.ptr);
    }

    bool accepts(std::string_view text) const override {
        const auto dot = text.find_first_of(".,");
        return text.find_first_not_of("0123456789.,") == std::string_view::npos
            && (dot == std::string_view::npos || text.find_first_of(".,", dot + 1) == std::string_view::npos)
            && UnitBox::accepts(text);
    }

    std::optional<double> value() const {
        if (!accepts(content)) return std::nullopt;
        auto text = content;
        std::replace(text.begin(), text.end(), ',', '.');
        double result = 0;
        const auto end = text.data() + text.size();
        const auto parsed = std::from_chars(text.data(), end, result, std::chars_format::fixed);
        if (parsed.ec != std::errc{} || parsed.ptr != end || result <= 0) return std::nullopt;
        return result;
    }

    bool is_valid() const override { return value().has_value(); }
};

struct ArticleEditor : EntityEditor<Article> {
    Ean13Box code;
    ArticleNameBox name;
    MeasurementBox height, width, depth, weight;
    QuantityBox quantity;

    explicit ArticleEditor(Article& value)
        : EntityEditor(value), height("mm", value.height_mm), width("mm", value.width_mm),
        depth("mm", value.depth_mm), weight("gr", value.weight_g) {
        name.content = value.name;
    }

    explicit ArticleEditor(std::unique_ptr<Article> defaults) : ArticleEditor(*defaults) {
        draft = std::move(defaults);
        apply.label = "Import";
        code.content = record.number;
        quantity.content = std::to_string(record.free_qty);
    }

    VerticalList fields() override {
        VerticalList form({ .gap = 12.0f, .align = Align::Stretch });
        if (draft) form.add(field(Lucide::barcode, "Article code", code));
        form.add(field(Lucide::package, "Article name", name));
        form.add(field(Lucide::move_vertical, "Height", height));
        form.add(field(Lucide::move_horizontal, "Width", width));
        form.add(field(Lucide::move_diagonal, "Depth", depth));
        form.add(field(Lucide::weight, "Weight", weight));
        if (draft) form.add(field(Lucide::boxes, "Initial quantity", quantity));
        else form.add(field(Lucide::boxes, "Free and allocated", article_stock(record)));
        return form;
    }

    bool fields_changed() const override {
        return (draft && (code.content != record.number || quantity.value() != record.free_qty))
            || name.content != record.name || height.value() != record.height_mm
            || width.value() != record.width_mm || depth.value() != record.depth_mm
            || weight.value() != record.weight_g;
    }

    bool is_valid() const override {
        return (!draft || (code.is_valid() && quantity.is_valid())) && name.is_valid()
            && height.is_valid() && width.is_valid() && depth.is_valid() && weight.is_valid();
    }

    void save_fields() override {
        if (draft) {
            record.number = code.content;
            record.free_qty = *quantity.value();
        }
        record.name = name.content;
        record.height_mm = *height.value();
        record.width_mm = *width.value();
        record.depth_mm = *depth.value();
        record.weight_g = *weight.value();
    }
};

} // namespace demo
