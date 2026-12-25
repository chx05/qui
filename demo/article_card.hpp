#pragma once

#include "../qui.hpp"
#include "entity_card.hpp"

#include <cstdint>
#include <format>
#include <optional>
#include <string>

namespace demo {
using namespace qui;

struct Article {
    std::string number, name;
    double height_mm = 0, width_mm = 0, depth_mm = 0, weight_g = 0;
    unsigned free_qty = 0, allocated_qty = 0;

    static constexpr auto title = "Article";
    static constexpr auto noun = "article";
    static constexpr auto plural = "articles";

    std::string formatted_number() const { return format_code(number); }
    double volume_dm3() const { return height_mm * width_mm * depth_mm / 1'000'000.0; }
    std::string formatted_volume() const {
        std::string out = std::format("{:.2f}", volume_dm3());
        if (out.find('.') != std::string::npos) {
            while (out.back() == '0') out.pop_back();
            if (out.back() == '.') out.pop_back();
        }
        return out == "-0" ? "0" : out;
    }

    static const auto& copy_fields() {
        static constexpr CopyField<Article> fields[] = {
            { Lucide::package, "Name", "name", [](const Article& a) { return a.name; } },
            { Lucide::move_vertical, "Height", "height", [](const Article& a) { return std::format("{}", a.height_mm); }, "mm" },
            { Lucide::move_horizontal, "Width", "width", [](const Article& a) { return std::format("{}", a.width_mm); }, "mm" },
            { Lucide::move_diagonal, "Depth", "depth", [](const Article& a) { return std::format("{}", a.depth_mm); }, "mm" },
            { Lucide::box, "Volume", "volume", [](const Article& a) { return a.formatted_volume(); }, "dm\xC2\xB3" },
            { Lucide::weight, "Weight", "weight", [](const Article& a) { return std::format("{}", a.weight_g); }, "gr" },
            { Lucide::boxes, "Free quantity", "free_qty", [](const Article& a) { return std::to_string(a.free_qty); } },
            { Lucide::boxes, "Allocated quantity", "allocated_qty", [](const Article& a) { return std::to_string(a.allocated_qty); } },
        };
        return fields;
    }

    std::string to_quoted_row() const {
        auto out = quote_field(number);
        for (const auto& field : copy_fields()) out += "," + quote_field(field.read(*this));
        return out;
    }
};

inline HorizontalList quantity_pair(std::uint64_t left, const char* separator, std::optional<unsigned> right) {
    return HorizontalList({ .gap = 6.0f, .align = Align::Center },
        BoldText(std::to_string(left)),
        BoldText(separator, { .profile = Profile::TextDisabled }),
        BoldText(right ? std::to_string(*right) : "-"));
}

inline HorizontalList article_stock(const Article& article) {
    return quantity_pair(article.free_qty, "+", article.allocated_qty);
}

struct ArticleCard : EntityCard<Article> {
    using EntityCard::EntityCard;

    VerticalList details() const override {
        return VerticalList({ .gap = 6.0f, .align = Align::Stretch },
            detail_row(Lucide::package, record.name));
    }

    Child footer() const override {
        return make_child(Aligned({ .align = Align::End }, article_stock(record)));
    }
};

struct DetailedArticleCard : ArticleCard {
    using ArticleCard::ArticleCard;

    VerticalList details() const override {
        auto fields = ArticleCard::details();
        for (const auto& field : Article::copy_fields()) {
            if (!field.unit) continue;
            fields.add(SplitRow(IconedText(field.icon, field.label, { .profile = Profile::TextDisabled }),
                Text(field.read(record) + " " + field.unit)));
        }
        return fields;
    }
};

} // namespace demo
