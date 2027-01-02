#pragma once

#include "../qui.hpp"
#include "article_card.hpp"
#include "article_editor.hpp"
#include "entity_editor.hpp"
#include "inventory_view.hpp"
#include "order_article_picker.hpp"
#include "order_card.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

struct OrderArticle {
    Article article;
    std::uint64_t requested = 0;
    bool in_inventory = false;
};

struct OrderArticleCard : ArticleCard {
    const OrderArticle& line;

    explicit OrderArticleCard(OrderArticle& value) : ArticleCard(value.article), line(value) {}

    void on_hover() override {
        ArticleCard::on_hover();
        if (!line.in_inventory || line.requested > record.stock().free_qty)
            draw_border = g_style.color(ColorSlot::Error);
    }

    Child footer() const override {
        const auto free_qty = line.in_inventory ? std::optional{ record.stock().free_qty } : std::nullopt;
        return make_child(Aligned({ .align = Align::End },
            quantity_pair(line.requested, "/", free_qty)));
    }
};

struct OrderCodeBox : TextBox {
    std::unordered_set<std::string> existing;

    bool is_valid() const override {
        return content.find_first_not_of("# \t\r\n") != std::string::npos
            && !existing.contains(format_code(content));
    }
};

struct OrderEditor : EntityEditor<Order> {
    static constexpr float min_article_width = 260.0f;
    Order& order;
    InventoryView* inventory;
    OrderCodeBox code;
    UtcDateTimeBox received_at, activated_at;
    TextBox recipient_address, recipient_email, recipient_name;
    std::unordered_map<std::string, OrderArticle> articles;
    ScrollableGrid article_grid{ { .min_column_width = min_article_width, .padding = 10.0f,
        .virtualize_rows = true, .selectable = true, .padding_top = field_gap } };
    ContextMenu article_menu;
    std::vector<std::string> article_targets;
    std::unordered_set<std::string> removed_codes;
    std::vector<OrderItem> added_items;
    std::unordered_map<std::string, std::uint64_t> original_quantities;
    Button add{ IconedText(Lucide::plus, "Add"), { .width = 80.0f, .profile = Profile::Primary } };
    std::optional<OrderArticlePicker> picker;
    std::optional<ArticleEditor> article_editor;
    TabsList compact_fields{ { .initial_tabs = { "Order", "Recipient" }, .context_menu = {},
        .closable = false, .addable = false } };
    TabsList compact_stacked{ { .initial_tabs = { "Order", "Recipient", "Articles" }, .context_menu = {},
        .closable = false, .addable = false } };

    explicit OrderEditor(Order& value, InventoryView* inventory = nullptr)
        : EntityEditor(value), order(value), inventory(inventory), received_at(value.received_at),
        activated_at(value.activated_at, true, Order::not_activated) {
        modal.width = 920.0f;
        modal.scroll.options.scrollable = false;
        status.options.disabled = true;
        activated_at.options.disabled = true;
        add.options.disabled = !inventory;
        recipient_address.content = value.recipient_address;
        recipient_email.content = value.recipient_email;
        recipient_name.content = value.recipient_name;

        // Keep first-occurrence order and sum repeated codes without changing order.items.
        for (const auto& item : order.items) {
            auto [it, inserted] = articles.try_emplace(item.article_code);
            auto& line = it->second;
            line.requested += item.quantity;
            if (inserted) {
                line.article.number = item.article_code;
                line.article.name = "Not in inventory";
                article_grid.add(OrderArticleCard(line));
            }
        }
        if (inventory) {
            for (const auto& row : inventory->rows) {
                auto it = articles.find(row.record.number);
                if (it == articles.end()) continue;
                it->second.article = row.record;
                it->second.in_inventory = true;
            }
        }
    }

    explicit OrderEditor(std::unique_ptr<Order> defaults, InventoryView* inventory = nullptr)
        : OrderEditor(*defaults, inventory) {
        draft = std::move(defaults);
        code.content = order.number;
        apply.label = "Create";
    }

    void show_article_menu(const std::vector<Card*>& cards) {
        article_targets.clear();
        for (auto* card : cards)
            article_targets.push_back(static_cast<OrderArticleCard&>(*card).record.number);
        article_menu = ContextMenu::for_selection(cards.size());
        article_menu.add(IconedText(Lucide::copy, "Copy"), "copy");
        if (cards.size() == 1) {
            if (articles.at(article_targets.front()).in_inventory)
                article_menu.add(IconedText(Lucide::pencil, "Modify"), "modify");
            else article_menu.add(ContextMenuHeading(IconedText(Lucide::pencil, "Modify", { .profile = Profile::TextDisabled })));
        }
        article_menu.add(IconedText(Lucide::list_ordered, "Modify quantity"), "quantity");
        article_menu.add(IconedText(Lucide::circle_minus, "Remove", { .profile = Profile::Error }), "remove");
        article_menu.open_at(GetMousePosition());
    }

    void edit_article() {
        if (!inventory || article_targets.size() != 1) return;
        for (auto& row : inventory->rows) {
            if (row.record.number != article_targets.front()) continue;
            inventory->options.open_editor(article_editor, row.record);
            return;
        }
    }

    void apply_quantities(const OrderArticlePicker& source) {
        if (!source.valid()) return;
        for (const auto* input : source.selected) {
            if (source.editing && !input->changed()) continue;
            const auto& article = input->article;
            const unsigned quantity = *input->value();
            if (source.editing) {
                auto& line = articles.at(article.number);
                auto original = original_quantities.try_emplace(article.number, line.requested).first;
                line.requested = quantity;
                if (line.requested == original->second) original_quantities.erase(original);
                continue;
            }
            auto [it, inserted] = articles.try_emplace(article.number, article, quantity, true);
            if (!inserted) continue;
            article_grid.add(OrderArticleCard(it->second));
            added_items.push_back({ article.number, quantity });
        }
    }

    void remove_articles() {
        std::unordered_set<std::string> targets(article_targets.begin(), article_targets.end());
        article_grid.grid().erase_if([&](const Child& child) {
            const auto& card = static_cast<const OrderArticleCard&>(*child);
            return targets.contains(card.record.number);
        });
        for (const auto& code : article_targets) {
            articles.erase(code);
            original_quantities.erase(code);
        }
        // Removing a draft addition cancels it. Only original rows need deletion on Apply.
        std::erase_if(added_items, [&](const OrderItem& item) { return targets.erase(item.article_code) != 0; });
        removed_codes.merge(targets);
    }

    // Handle the menu inside the order modal, after the grid finishes iterating its cards.
    void render_article_menu() {
        const auto cards = article_grid.grid().take_context_cards();
        if (!cards.empty()) show_article_menu(cards);
        article_menu.render();
        const auto action = article_menu.take_selection();
        if (!action) return;
        if (action->key == "copy") {
            const auto& first = article_targets.front();
            std::string text = article_targets.size() == 1
                ? format_order_item(first, articles.at(first).requested) : first;
            for (std::size_t i = 1; i < article_targets.size(); ++i)
                text += "," + article_targets[i];
            SetClipboardText(text.c_str());
        }
        else if (action->key == "modify") {
            article_menu = {};
            edit_article();
        }
        else if (action->key == "quantity") {
            article_menu = {};
            picker.emplace(article_targets, articles);
        }
        else if (action->key == "remove") remove_articles();
    }

    bool render_overlay(Rectangle parent, bool enabled) {
        add.on_click = [this] { if (inventory) picker.emplace(*inventory, articles); };
        const bool saved = EntityEditor<Order>::render_overlay(parent, enabled && !article_editor && !picker);
        if (picker) {
            if (picker->render_overlay(parent, enabled)) apply_quantities(*picker);
            if (!picker->dialog.modal.open) picker.reset();
        }
        if (article_editor) {
            if (article_editor->render_overlay(parent, enabled)) {
                const auto& article = article_editor->record;
                inventory->invalidate_records();
                articles.at(article.number).article = article;
                article_grid.grid().invalidate_layout();
            }
            if (!article_editor->modal.open) article_editor.reset();
        }
        return saved;
    }

    VerticalList order_fields() {
        VerticalList form({ .gap = 12.0f, .align = Align::Stretch });
        if (draft) form.add(field(Lucide::hash, "Order code", code));
        else form.add(field(Lucide::badge_check, "Status", status));
        form.add(field(Lucide::inbox, "Received at", received_at));
        if (!draft) form.add(field(Lucide::calendar_check, "Activated at", activated_at));
        form.add(field(Lucide::map_pin, "Recipient address", recipient_address));
        form.add(field(Lucide::mail, "Recipient email", recipient_email));
        form.add(field(Lucide::user_round, "Recipient name", recipient_name));
        return form;
    }

    // The form sets the preferred height. Only the cards scroll inside the space below their heading.
    struct Columns : Component {
        // The entire heading starts level with the first field, including the taller button.
        struct ArticlesHeading : Component {
            Button& add;
            float padding;
            std::size_t count;
            IconedText title{ Lucide::boxes, "Articles", { .profile = Profile::TextDisabled } };
            std::optional<Badge> badge;

            explicit ArticlesHeading(OrderEditor& editor)
                : add(editor.add), padding(editor.article_grid.grid().options.padding),
                count(editor.article_grid.grid().selected_count()) {
                if (count) badge.emplace(selection_badge(count));
            }

            LayoutSize measure(float available_w, float available_h) override {
                const float title_h = title.measure(available_w, available_h).height;
                const float button_h = add.measure(available_w, available_h).height;
                return { available_w, std::max(title_h, button_h) };
            }

            void render(Rectangle bounds) override {
                const float pad = padding * g_ctx.dpi_scale;
                const float gap = 8.0f * g_ctx.dpi_scale;
                const LayoutSize title_sz = title.measure(bounds.width, bounds.height);
                const LayoutSize btn = add.measure(bounds.width, bounds.height);
                const float right = bounds.x + bounds.width - pad - btn.width;
                title.render({ bounds.x + pad, bounds.y, title_sz.width, bounds.height });
                add.render({ right, bounds.y + (bounds.height - btn.height) * 0.5f, btn.width, btn.height });
                if (!badge) return;
                const float x = bounds.x + pad + title_sz.width + gap;
                const float room = right - gap - x;
                if (badge->measure(room, bounds.height).width > room)
                    badge->label = std::to_string(count);
                if (badge->measure(room, bounds.height).width <= room)
                    badge->render({ x, bounds.y, room, bounds.height });
            }
        };

        OrderEditor& editor;
        VerticalList inputs, items;

        explicit Columns(OrderEditor& editor)
            : editor(editor), inputs(editor.order_fields()), items({ .gap = 0.0f, .align = Align::Stretch }) {
            items.add(ArticlesHeading(editor));
            items.add(editor.article_grid);
        }

        bool expands_y() const override { return true; }

        static bool stacked(float width) {
            return width < (280.0f + 20.0f + min_article_width) * g_ctx.dpi_scale;
        }

        LayoutSize measure(float width, float height) override {
            const float s = g_ctx.dpi_scale;
            const float input_h = inputs.measure(stacked(width) ? width : 280.0f * s, height).height;
            return { width, input_h + (stacked(width) ? 240.0f * s : 0.0f) };
        }

        // On very short windows keep all fields reachable without moving the dialog or its actions.
        void render_compact(Rectangle bounds, bool below) {
            auto& tabs = below ? editor.compact_stacked : editor.compact_fields;
            const float tab_h = tabs.measure(bounds.width, bounds.height).height;
            tabs.render({ bounds.x, bounds.y, bounds.width, tab_h });
            bounds.y += tab_h + 6.0f * g_ctx.dpi_scale;
            bounds.height -= tab_h + 6.0f * g_ctx.dpi_scale;
            if (tabs.active_tab_title() == "Articles") {
                items.render(bounds);
                return;
            }
            const auto split = inputs.children.size() - 3;
            const bool recipient = tabs.active_tab_title() == "Recipient";
            const auto end = recipient ? inputs.children.size() : split;
            VerticalList group({ .gap = 0.0f, .align = Align::Stretch });
            for (std::size_t i = recipient ? split : 0; i < end; ++i) group.add(*inputs.children[i]);
            const float extra = bounds.height - group.measure(bounds.width, bounds.height).height;
            const float gaps = static_cast<float>(group.children.size() - 1) * g_ctx.dpi_scale;
            group.options.gap = std::clamp(extra / gaps, 0.0f, 12.0f);
            group.render(bounds);
        }

        void render(Rectangle bounds) override {
            render_columns(bounds);
            editor.render_article_menu();
        }

        void render_columns(Rectangle bounds) {
            const float s = g_ctx.dpi_scale;
            const float gap = 20.0f * s;
            const bool below = stacked(bounds.width);
            const float input_w = below ? bounds.width : 280.0f * s;
            const float available_h = bounds.height - (below ? 140.0f * s : 0.0f);
            const float preferred_h = inputs.measure(input_w, bounds.height).height;
            const float gaps = static_cast<float>(inputs.children.size() - 1) * s;
            const float spacing = std::min(inputs.options.gap, inputs.options.gap + (available_h - preferred_h) / gaps);
            if (spacing < 3.0f) {
                render_compact({ bounds.x, bounds.y, input_w, bounds.height }, below);
                if (below) return;
            }
            else {
                inputs.options.gap = spacing;
                const float input_h = std::min(preferred_h, available_h);
                inputs.render({ bounds.x, bounds.y, input_w, input_h });
                if (below) {
                    bounds.y += input_h + gap;
                    bounds.height -= input_h + gap;
                }
            }

            if (!below) {
                bounds.x += input_w + gap;
                bounds.width -= input_w + gap;
            }
            items.render(bounds);
        }
    };

    VerticalList fields() override {
        return VerticalList({ .align = Align::Stretch, .expand_y = true }, Columns(*this));
    }

    bool fields_changed() const override {
        return (draft && code.content != order.number)
            || !removed_codes.empty() || !added_items.empty() || !original_quantities.empty()
            || received_at.value() != order.received_at
            || recipient_address.content != order.recipient_address
            || recipient_email.content != order.recipient_email
            || recipient_name.content != order.recipient_name;
    }

    bool is_valid() const override { return (!draft || code.is_valid()) && received_at.is_valid(); }

    void save_fields() override {
        if (draft) order.number = code.content;
        if (!removed_codes.empty()) {
            std::erase_if(order.items, [&](const OrderItem& item) { return removed_codes.contains(item.article_code); });
            removed_codes.clear();
        }
        order.items.insert(order.items.end(), added_items.begin(), added_items.end());
        added_items.clear();
        if (!original_quantities.empty()) {
            // Adjust repeated codes from the last row back, preserving earlier rows and their order.
            for (auto it = order.items.rbegin(); it != order.items.rend(); ++it) {
                const auto found = original_quantities.find(it->article_code);
                if (found == original_quantities.end()) continue;
                auto& total = found->second;
                const auto requested = articles.at(it->article_code).requested;
                if (total == requested) continue;
                const auto earlier = total - it->quantity;
                it->quantity = requested > earlier ? static_cast<unsigned>(requested - earlier) : 0;
                total = earlier + it->quantity;
            }
            std::erase_if(order.items, [&](const OrderItem& item) {
                return !item.quantity && original_quantities.contains(item.article_code);
            });
            original_quantities.clear();
        }
        order.received_at = *received_at.value();
        order.recipient_address = recipient_address.content;
        order.recipient_email = recipient_email.content;
        order.recipient_name = recipient_name.content;
    }
};

} // namespace demo
