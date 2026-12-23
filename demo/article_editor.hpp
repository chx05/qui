#pragma once

#include "../qui.hpp"
#include "article_card.hpp"
#include "entity_editor.hpp"

#include <algorithm>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace demo {
using namespace qui;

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
    TextBox name;
    MeasurementBox height, width, depth, weight;

    explicit ArticleEditor(Article& value)
        : EntityEditor(value), height("mm", value.height_mm), width("mm", value.width_mm),
        depth("mm", value.depth_mm), weight("gr", value.weight_g) {
        name.content = value.name;
    }

    VerticalList fields() override {
        return VerticalList({ .gap = 12.0f, .align = Align::Stretch },
            field(Lucide::package, "Article name", name),
            field(Lucide::move_vertical, "Height", height),
            field(Lucide::move_horizontal, "Width", width),
            field(Lucide::move_diagonal, "Depth", depth),
            field(Lucide::weight, "Weight", weight),
            field(Lucide::boxes, "Free and allocated", article_stock(record)));
    }

    bool fields_changed() const override {
        return name.content != record.name || height.value() != record.height_mm
            || width.value() != record.width_mm || depth.value() != record.depth_mm
            || weight.value() != record.weight_g;
    }

    bool is_valid() const override {
        return name.content.find_first_not_of(" \t\r\n") != std::string::npos
            && height.is_valid() && width.is_valid() && depth.is_valid() && weight.is_valid();
    }

    void save_fields() override {
        record.name = name.content;
        record.height_mm = *height.value();
        record.width_mm = *width.value();
        record.depth_mm = *depth.value();
        record.weight_g = *weight.value();
    }
};

} // namespace demo
