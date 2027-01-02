#pragma once

#include "../qui.hpp"
#include "entity_card.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

struct Location {
    std::string code;
    unsigned free_qty = 0, allocated_qty = 0;

    bool operator==(const Location&) const = default;
    std::uint64_t total() const { return std::uint64_t{free_qty} + allocated_qty; }

    static bool accepts(std::string_view code) {
        return code.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz.")
            == std::string_view::npos;
    }

    static bool valid_code(std::string_view code) {
        return code.size() == 11 && code[3] == '.' && code[7] == '.'
            && std::ranges::count(code, '.') == 2 && accepts(code);
    }

    static std::string normalize(std::string code) {
        for (char& ch : code)
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        return code;
    }
};

struct ArticleStock {
    std::uint64_t free_qty = 0, allocated_qty = 0;
    std::uint64_t total() const { return free_qty + allocated_qty; }
};

// Keep insertion order for the grid. Only occupied locations count towards an article.
class ArticleLocations {
    std::vector<Location> entries;

public:
    ArticleLocations() = default;
    ArticleLocations(std::initializer_list<Location> initial) {
        for (const auto& location : initial)
            if (!add(location)) throw std::invalid_argument("Invalid, empty or duplicate article location");
    }

    auto begin() const { return entries.begin(); }
    auto end() const { return entries.end(); }
    auto size() const { return entries.size(); }
    bool empty() const { return entries.empty(); }
    bool operator==(const ArticleLocations&) const = default;

    bool contains(const std::string& code) const {
        return std::ranges::find(entries, Location::normalize(code), &Location::code) != end();
    }

    bool add(Location location) {
        if (!Location::valid_code(location.code) || !location.total() || contains(location.code)) return false;
        location.code = Location::normalize(std::move(location.code));
        entries.push_back(std::move(location));
        return true;
    }

    bool set_free(const std::string& code, unsigned quantity) {
        const auto it = std::ranges::find(entries, Location::normalize(code), &Location::code);
        if (it == entries.end()) return false;
        it->free_qty = quantity;
        if (!it->total()) entries.erase(it);
        return true;
    }

    ArticleStock stock() const {
        ArticleStock sum;
        for (const auto& location : entries) {
            sum.free_qty += location.free_qty;
            sum.allocated_qty += location.allocated_qty;
        }
        return sum;
    }
};

struct Article {
    std::string number, name;
    double height_mm = 0, width_mm = 0, depth_mm = 0, weight_g = 0;
    ArticleLocations locations;

    ArticleStock stock() const { return locations.stock(); }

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
            { Lucide::boxes, "Free quantity", "free_qty", [](const Article& a) { return std::to_string(a.stock().free_qty); } },
            { Lucide::boxes, "Allocated quantity", "allocated_qty", [](const Article& a) { return std::to_string(a.stock().allocated_qty); } },
        };
        return fields;
    }

    std::string to_quoted_row() const {
        auto out = quote_field(number);
        for (const auto& field : copy_fields()) out += "," + quote_field(field.read(*this));
        return out;
    }
};

inline HorizontalList quantity_pair(std::uint64_t left, const char* separator, std::optional<std::uint64_t> right) {
    return HorizontalList({ .gap = 6.0f, .align = Align::Center },
        BoldText(std::to_string(left)),
        BoldText(separator, { .profile = Profile::TextDisabled }),
        BoldText(right ? std::to_string(*right) : "-"));
}

inline HorizontalList article_stock(const Article& article) {
    const auto stock = article.stock();
    return quantity_pair(stock.free_qty, "+", stock.allocated_qty);
}

struct ArticleCard : EntityCard<Article> {
    using EntityCard::EntityCard;

    VerticalList details() const override {
        return VerticalList({ .gap = 6.0f, .align = Align::Stretch },
            detail_row(Lucide::package, record.name));
    }

    Child footer() const override {
        const auto count = record.locations.size();
        return make_child(SplitRow(
            IconedText(Lucide::map_pin, std::format("{} {}", count, count == 1 ? "location" : "locations"),
                { .profile = Profile::TextDisabled }), article_stock(record)));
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
