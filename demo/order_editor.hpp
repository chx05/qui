#pragma once

#include "../qui.hpp"
#include "entity_editor.hpp"
#include "order_card.hpp"

namespace demo {
using namespace qui;

struct OrderEditor : EntityEditor<Order> {
    Order& order;
    UtcDateTimeBox received_at, activated_at;
    TextBox recipient_address, recipient_email, recipient_name;

    explicit OrderEditor(Order& value)
        : EntityEditor(value), order(value), received_at(value.received_at),
        activated_at(value.activated_at, true, Order::not_activated) {
        recipient_address.content = value.recipient_address;
        recipient_email.content = value.recipient_email;
        recipient_name.content = value.recipient_name;
    }

    VerticalList fields() override {
        return VerticalList({ .gap = 12.0f, .align = Align::Stretch },
            field(Lucide::badge_check, "Status", status),
            field(Lucide::inbox, "Received at", received_at),
            field(Lucide::calendar_check, "Activated at (optional)", activated_at),
            field(Lucide::map_pin, "Recipient address", recipient_address),
            field(Lucide::mail, "Recipient email", recipient_email),
            field(Lucide::user_round, "Recipient name", recipient_name));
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
