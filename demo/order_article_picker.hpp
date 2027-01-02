#pragma once

#include "../qui.hpp"
#include "article_card.hpp"
#include "article_editor.hpp"
#include "entity_view.hpp"
#include "inventory_view.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

struct OrderArticlePicker {
    struct Catalog : EntityView<InventoryViewOptions> {
        std::unordered_set<const Article*> hidden;

        explicit Catalog(InventoryViewOptions opts = {}) : EntityView({}, std::move(opts)) {
            options.title = "Add articles";
        }

        std::size_t selected_count() const { return hidden.size() + cards.grid().selected_count(); }

        Child header_controls(float width) override {
            return totals.controls(masks, width, selected_count());
        }

        LayoutSize measure(float width, float height) override {
            return { width, std::min(height, 520.0f * g_ctx.dpi_scale) };
        }

        void render(Rectangle bounds) override {
            auto& grid = cards.grid();
            if (needs_refresh()) {
                // Cards can be rebuilt or filtered out. Rows keep their identity throughout the dialog.
                for (auto* card : grid.selected_cards())
                    hidden.insert(&static_cast<ArticleCard&>(*card).record);
                refresh();
                for (auto& child : grid.children) {
                    auto& card = static_cast<ArticleCard&>(*child);
                    card.options.disabled = !card.record.stock().free_qty;
                    if (hidden.erase(&card.record)) grid.selection.ids.insert(card.id);
                }
            }
            // The modal already supplies the page's outer inset.
            const float pad = page_padding * g_ctx.dpi_scale;
            render_content({ bounds.x - pad, bounds.y, bounds.width + 2 * pad, bounds.height },
                bounds.height < 260.0f * g_ctx.dpi_scale);
        }
    };

    struct RequestedQuantity : QuantityBox {
        const Article& article;
        std::uint64_t initial;
        bool in_inventory;

        explicit RequestedQuantity(const Article& article, std::uint64_t initial = 1, bool in_inventory = true)
            : article(article), initial(initial), in_inventory(in_inventory) {
            content = std::to_string(initial);
        }

        bool changed() const {
            // Repeated rows can sum to more than a single unsigned quantity can hold.
            const auto quantity = value();
            return quantity ? *quantity != initial : content != std::to_string(initial);
        }

        bool is_valid() const override {
            const auto quantity = value();
            return quantity && *quantity > 0 && *quantity <= article.stock().free_qty;
        }

        bool show_error_border() const override { return !is_valid(); }
    };

    StepModal dialog;
    bool editing = false;
    Catalog catalog;
    std::unordered_map<const Article*, RequestedQuantity> drafts;
    std::vector<RequestedQuantity*> selected;
    ScrollView quantities{ VerticalList{} };

    explicit OrderArticlePicker(const InventoryView& inventory, const auto& existing)
        : catalog(inventory.options) {
        for (const auto& row : inventory.rows)
            if (!existing.contains(row.record.number)) catalog.add_record(row.record);
        dialog.finish_label = "Add";
        dialog.show();
    }

    // The order editor owns these snapshots and keeps them stable while the child modal is open.
    OrderArticlePicker(const std::vector<std::string>& targets, const auto& existing)
        : editing(true) {
        for (const auto& code : targets) {
            const auto& line = existing.at(code);
            auto& input = drafts.try_emplace(&line.article, line.article, line.requested, line.in_inventory).first->second;
            selected.push_back(&input);
        }
        build_fields();
        dialog.finish_label = "Apply";
        dialog.show();
    }

    void prepare_quantities() {
        const auto& grid = catalog.cards.grid();
        selected.clear();
        for (const auto& row : catalog.rows) {
            const auto& article = row.record;
            if (!catalog.hidden.contains(&article) && (!row.card || !grid.selection.ids.contains(row.card->id))) continue;
            auto& input = drafts.try_emplace(&article, article).first->second;
            selected.push_back(&input);
        }
        build_fields();
    }

    void build_fields() {
        VerticalList fields({ .gap = 16.0f, .align = Align::Stretch, .padding_x = 6.0f });
        for (auto* input : selected) {
            const auto& article = input->article;
            const auto stock = input->in_inventory ? std::format("{} free", article.stock().free_qty) : "-";
            fields.add(VerticalList({ .gap = 6.0f, .align = Align::Stretch },
                BoldText(article.name, { .size = TextSize::SuperRegular, .wrap = true }),
                Text(std::format("{}   /   {}", article.formatted_number(), stock),
                    { .profile = Profile::TextDisabled, .wrap = true }),
                *input));
        }
        quantities.content = make_child(std::move(fields));
        quantities.scroll_y = 0;
    }

    bool valid() const {
        // Existing shortages may be left untouched when editing other rows in a selection.
        bool any = false;
        for (const auto* input : selected) {
            if (editing && !input->changed()) continue;
            if (!input->is_valid()) return false;
            any = true;
        }
        return any;
    }

    bool render_overlay(Rectangle parent, bool enabled) {
        VerticalList form({ .gap = 14.0f, .align = Align::Stretch },
            BoldText("Requested quantities", { .size = TextSize::SuperTitle }), Divider{}, quantities);
        const ModalStep quantity_step{ form, 440.0f, [this] { return valid(); } };
        if (editing) return dialog.render_overlay(parent, std::span{ &quantity_step, 1 }, enabled);
        const ModalStep steps[] = {
            { catalog, 960.0f, [this] { return catalog.selected_count() > 0; }, [this] { prepare_quantities(); } },
            quantity_step
        };
        return dialog.render_overlay(parent, steps, enabled);
    }
};

} // namespace demo
