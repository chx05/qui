#pragma once

#include "../qui.hpp"
#include "article_card.hpp"
#include "article_editor.hpp"
#include "entity_view.hpp"

#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace demo {

inline bool matches_article(const Article& article, std::string_view query) {
    const SearchQuery search{ query };
    if (query.empty() || search.contains(article.formatted_number())
        || search.contains(std::format("{} + {}", article.free_qty, article.allocated_qty))) return true;
    for (const auto& field : Article::copy_fields())
        if (search.contains(field.read(article))) return true;
    return false;
}

struct InventoryViewOptions {
    using Record = Article;
    using Editor = ArticleEditor;
    using Totals = NoTotals;
    static constexpr EntityMask<Article> masks[] = {
        EntityMask<Article>::make<ArticleCard>("Base"),
        EntityMask<Article>::make<DetailedArticleCard>("Detailed"),
    };
    static constexpr auto matches = matches_article;

    std::string title = "Inventory";
    float min_card_width = 280.0f;
    float gap = 16.0f;
    unsigned search_debounce_ms = 500;
    bool search_require_enter = false;

    void open_editor(std::optional<ArticleEditor>& editor, Article& article) const {
        editor.emplace(article);
    }
};

struct InventoryView : EntityView<InventoryViewOptions> {
    using EntityView::EntityView;
    Button new_article{ "New", { .width = 80.0f, .profile = Profile::Primary } };

    void open_new() {
        std::unordered_set<std::string> codes;
        for (const auto& row : rows) codes.insert(row.record.number);

        // Continue the demo's internal EAN-13 series, including records hidden by search.
        std::string number;
        for (std::size_t i = 1; ; ++i) {
            number = std::format("2{:011}", i);
            number += Ean13Box::check_digit(number);
            if (!codes.contains(number)) break;
        }
        editor.emplace(std::make_unique<Article>(number, "New article", 1, 1, 1, 1, 0, 0));
        editor->code.available = [codes = std::move(codes)](std::string_view code) {
            return !codes.contains(std::string(code));
        };
    }

    Child header_controls(float width) override {
        new_article.on_click = [this] { open_new(); };
        HorizontalList tools({ .gap = 8.0f, .align = Align::Center }, masks, new_article);
        const auto count = cards.grid().selected_count();
        if (tools.measure(width, 0).width > width)
            return status_controls(VerticalList({ .gap = 8.0f }, masks, new_article), width, count);
        return status_controls(std::move(tools), width, count);
    }
};

} // namespace demo
