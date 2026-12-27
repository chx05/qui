#pragma once

#include "../qui.hpp"
#include "entity_view.hpp"
#include "inventory_view.hpp"
#include "order_card.hpp"
#include "order_editor.hpp"

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace demo {
using namespace qui;

inline bool matches_order(const Order& order, std::string_view query) {
    const SearchQuery search{ query };
    if (search.status(order.status_label()) || search.contains(order.formatted_number())
        || search.contains(order.recipient_name) || search.contains(order.recipient_address)
        || search.contains(order.recipient_email) || search.contains(order.formatted_received_at())
        || search.contains(order.activated_at ? order.formatted_activated_at() : Order::not_activated)
        || search.contains(std::to_string(order.items.size())) || search.contains(std::to_string(order.total_pieces())))
        return true;
    for (const auto& item : order.items)
        if (search.contains(format_code(item.article_code)) || search.contains(std::to_string(item.quantity))) return true;
    return false;
}

struct OrderTotals {
    int inactive_count = 0, allocated_count = 0;

    void add(const Order& order) {
        if (order.status == OrderStatus::Allocated) ++allocated_count;
        else ++inactive_count;
    }

    template <typename Tools>
    Child controls(Tools&& tools, float width, std::size_t selected = 0) const {
        return status_controls(std::forward<Tools>(tools), width, selected,
            status_counter(Order::statuses[0], inactive_count),
            status_counter(Order::statuses[1], allocated_count));
    }
};

using OrderMask = EntityMask<Order>;

struct OrdersViewOptions {
    using Record = Order;
    using Editor = OrderEditor;
    using Totals = OrderTotals;
    static constexpr OrderMask masks[] = {
        OrderMask::make<OrderCard>("Base"),
        OrderMask::make<DetailedOrderCard>("Detailed"),
    };
    static constexpr auto matches = matches_order;

    std::string title = "Orders";
    float min_card_width = 280.0f;
    float gap = 16.0f;
    unsigned search_debounce_ms = 500;
    bool search_require_enter = false;
    InventoryView* inventory = nullptr;

    void open_editor(std::optional<OrderEditor>& editor, Order& order) const {
        editor.emplace(order, inventory);
    }
};

struct OrdersView : EntityView<OrdersViewOptions> {
    using EntityView::EntityView;
    Button new_order{ "New", { .width = 80.0f, .profile = Profile::Primary } };

    void open_new() {
        std::unordered_set<std::string> codes;
        for (const auto& row : rows) codes.insert(row.record.formatted_number());

        auto order = std::make_unique<Order>();
        do {
            order->number = Order::next_code();
        } while (codes.contains(order->formatted_number()));
        order->received_at = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        editor.emplace(std::move(order), options.inventory);
        editor->code.existing = std::move(codes);
    }

    Child header_controls(float width) override {
        new_order.on_click = [this] { open_new(); };
        return header_with_action(width, new_order);
    }
};

} // namespace demo
