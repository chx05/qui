#pragma once

#include "../qui.hpp"
#include "article_card.hpp"
#include "entity_editor.hpp"
#include "inventory_view.hpp"
#include "order_card.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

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
        if (line.in_inventory && line.requested > record.free_qty)
            draw_border = g_style.color(ColorSlot::Error);
    }

    Child footer() const override {
        const auto free_qty = line.in_inventory ? std::optional{ record.free_qty } : std::nullopt;
        return make_child(Aligned({ .align = Align::End },
            quantity_pair(line.requested, "/", free_qty)));
    }
};

struct OrderEditor : EntityEditor<Order> {
    static constexpr float min_article_width = 260.0f;
    Order& order;
    UtcDateTimeBox received_at, activated_at;
    TextBox recipient_address, recipient_email, recipient_name;
    std::unordered_map<std::string, OrderArticle> articles;
    ScrollableGrid article_grid{ { .min_column_width = min_article_width, .padding = 10.0f,
        .virtualize_rows = true } };
    TabsList compact_fields{ { .initial_tabs = { "Order", "Recipient" }, .context_menu = {},
        .closable = false, .addable = false } };
    TabsList compact_stacked{ { .initial_tabs = { "Order", "Recipient", "Articles" }, .context_menu = {},
        .closable = false, .addable = false } };

    explicit OrderEditor(Order& value, const InventoryView* inventory = nullptr)
        : EntityEditor(value), order(value), received_at(value.received_at),
        activated_at(value.activated_at, true, Order::not_activated) {
        modal.width = 920.0f;
        modal.scroll.options.scrollable = false;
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

    VerticalList order_fields() {
        return VerticalList({ .gap = 12.0f, .align = Align::Stretch },
            field(Lucide::badge_check, "Status", status),
            field(Lucide::inbox, "Received at", received_at),
            field(Lucide::calendar_check, "Activated at (optional)", activated_at),
            field(Lucide::map_pin, "Recipient address", recipient_address),
            field(Lucide::mail, "Recipient email", recipient_email),
            field(Lucide::user_round, "Recipient name", recipient_name));
    }

    // The form sets the preferred height. Only the cards scroll inside the space below their heading.
    struct Columns : Component {
        OrderEditor& editor;
        VerticalList inputs, items;

        explicit Columns(OrderEditor& editor)
            : editor(editor), inputs(editor.order_fields()), items({ .gap = 6.0f, .align = Align::Stretch },
                IconedText(Lucide::boxes, "Articles", { .profile = Profile::TextDisabled })) {
            if (editor.articles.empty()) items.add(Text("No articles", { .profile = Profile::TextDisabled }));
            else items.add(editor.article_grid);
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
            const int start = tabs.active_tab_title() == "Recipient" ? 3 : 0;
            VerticalList group({ .gap = 0.0f, .align = Align::Stretch });
            for (int i = start; i < start + 3; ++i) group.add(*inputs.children[i]);
            const float extra = bounds.height - group.measure(bounds.width, bounds.height).height;
            group.options.gap = std::clamp(extra / (2.0f * g_ctx.dpi_scale), 0.0f, 12.0f);
            group.render(bounds);
        }

        void render(Rectangle bounds) override {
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
        return received_at.value() != order.received_at
            || (order.activated_at ? activated_at.value() != order.activated_at : !activated_at.content.empty())
            || recipient_address.content != order.recipient_address
            || recipient_email.content != order.recipient_email
            || recipient_name.content != order.recipient_name;
    }

    bool is_valid() const override { return received_at.is_valid() && activated_at.is_valid(); }

    void save_fields() override {
        order.received_at = *received_at.value();
        order.activated_at = activated_at.value();
        order.recipient_address = recipient_address.content;
        order.recipient_email = recipient_email.content;
        order.recipient_name = recipient_name.content;
    }
};

} // namespace demo
