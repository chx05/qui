#pragma once

#include "article_card.hpp"
#include "article_editor.hpp"
#include "entity_view.hpp"

#include <format>
#include <optional>
#include <string>
#include <string_view>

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

using InventoryView = EntityView<InventoryViewOptions>;

} // namespace demo
