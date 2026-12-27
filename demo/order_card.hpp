#pragma once

#include "../qui.hpp"
#include "entity_card.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <vector>

namespace demo {
using namespace qui;

enum class OrderStatus {
    Inactive = 0,
    Allocated,
};

struct OrderItem {
    std::string article_code;
    unsigned quantity = 1;
};

inline std::string format_order_item(const std::string& code, std::uint64_t quantity) {
    return std::format("{} x {}", quantity, code);
}

struct Order {
    std::string number;
    OrderStatus status = OrderStatus::Inactive;
    std::chrono::sys_seconds received_at{};
    std::optional<std::chrono::sys_seconds> activated_at;
    std::vector<OrderItem> items;
    std::string recipient_address, recipient_email, recipient_name;

    static constexpr auto title = "Order";
    static constexpr auto noun = "order";
    static constexpr auto plural = "orders";
    static constexpr auto not_activated = "Not activated";
    static std::string next_code() {
        static std::uint64_t counter = 1000;
        return "ORD-" + std::to_string(counter++);
    }

    static constexpr StatusOption statuses[] = {
        { "Inactive", Profile::Warning, "Deallocate", true },
        { "Allocated", Profile::Success, "Allocate", true }
    };

    StatusOption status_info() const { return statuses[static_cast<std::size_t>(status)]; }
    const char* status_label() const { return status_info().label; }
    OrderStatus next_status() const {
        return status == OrderStatus::Inactive ? OrderStatus::Allocated : OrderStatus::Inactive;
    }

    void set_status(OrderStatus next) {
        if (next == OrderStatus::Inactive) activated_at.reset();
        else if (status != next || !activated_at)
            activated_at = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        status = next;
    }

    std::string formatted_number() const { return format_code(number); }
    std::string formatted_received_at() const { return format_datetime(received_at); }
    std::string formatted_activated_at() const {
        return activated_at ? format_datetime(*activated_at) : std::string{};
    }

    std::uint64_t total_pieces() const {
        std::uint64_t total = 0;
        for (const auto& item : items) total += item.quantity;
        return total;
    }

    std::string formatted_items() const {
        std::string out;
        for (const auto& item : items) {
            if (!out.empty()) out += '\n';
            out += format_order_item(item.article_code, item.quantity);
        }
        return out;
    }

    std::string to_quoted_row() const {
        return quoted_row({ number, status_label(), formatted_received_at(), formatted_activated_at(),
            formatted_items(), recipient_address, recipient_email, recipient_name });
    }

    static const auto& copy_fields() {
        static constexpr CopyField<Order> fields[] = {
            { Lucide::user_round, "Recipient", "recipient", [](const Order& o) { return o.recipient_name; } },
            { Lucide::map_pin, "Address", "address", [](const Order& o) { return o.recipient_address; } },
            { Lucide::mail, "Email", "email", [](const Order& o) { return o.recipient_email; } },
            { Lucide::boxes, "Items", "items", [](const Order& o) { return o.formatted_items(); } },
        };
        return fields;
    }
};

using OrderMenu = EntityMenu<Order>;
using OrderCardOptions = EntityCardOptions<Order>;

struct OrderCard : EntityCard<Order> {
    using EntityCard::EntityCard;
    Order& order = record;

    VerticalList details() const override {
        return VerticalList({ .gap = 6.0f, .align = Align::Stretch },
            detail_row(Lucide::user_round, order.recipient_name));
    }

    Child footer() const override {
        const auto count = order.items.size();
        return make_child(SplitRow(
            IconedText(Lucide::boxes, std::format("{} {}", count, count == 1 ? "item" : "items"),
                { .profile = Profile::TextDisabled }),
            BoldText(format_pieces(order.total_pieces()), { .size = TextSize::Title })));
    }
};

struct DetailedOrderCard : OrderCard {
    using OrderCard::OrderCard;

    VerticalList details() const override {
        auto fields = OrderCard::details();
        fields.add(detail_row(Lucide::map_pin, order.recipient_address));
        fields.add(detail_row(Lucide::mail, order.recipient_email));
        fields.add(detail_row(Lucide::inbox, "Received " + order.formatted_received_at()));
        fields.add(detail_row(Lucide::calendar_check, order.activated_at
            ? "Activated " + order.formatted_activated_at() : Order::not_activated));
        return fields;
    }
};

} // namespace demo
