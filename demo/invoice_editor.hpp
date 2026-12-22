#pragma once

#include "../qui.hpp"
#include "invoice_card.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

struct InvoiceEditor {
    Invoice& invoice;
    Modal modal{ .width = 500.0f };
    ComboBox customer, service, status;
    CurrencyBox amount;
    std::string last_amount;
    Button done{ "Done", { .width = 96.0f } };

    InvoiceEditor(Invoice& inv, const std::vector<std::string>& customers,
        const std::vector<std::string>& services)
        : invoice(inv), customer(selector(customers, inv.customer)), service(selector(services, inv.service)),
        status({ "Unpaid", "Paid" }, { .selected = static_cast<std::size_t>(inv.status) }),
        amount(Text(inv.currency, { .profile = Profile::TextDisabled, .bold = true })) {
        amount.options.hint = "Enter an amount";
        amount.set_value(inv.price);
        last_amount = amount.content;
        modal.show();
    }

    static ComboBox selector(const std::vector<std::string>& names, const std::string& value) {
        std::vector<Label> items;
        std::size_t selected = names.size();
        for (const auto& name : names) {
            if (value == name) selected = items.size();
            items.emplace_back(name);
        }
        if (selected == names.size()) items.emplace_back(value);
        return ComboBox(std::move(items), { .selected = selected });
    }

    bool apply_changes() {
        const auto payment = static_cast<InvoiceStatus>(status.selected_index());
        const auto& customer_name = customer.selected_item()->text();
        const auto& service_name = service.selected_item()->text();
        // Opening the form alone must not round a stored price to display precision.
        double price = invoice.price;
        if (amount.content != last_amount) {
            price = amount.value().value_or(price);
            last_amount = amount.content;
        }
        if (payment == invoice.status && customer_name == invoice.customer &&
            service_name == invoice.service && price == invoice.price) return false;
        invoice.status = payment;
        invoice.customer = customer_name;
        invoice.service = service_name;
        invoice.price = price;
        return true;
    }

    static HorizontalList caption(Lucide icon, const char* name) {
        return HorizontalList(IconedText(icon, name, { .profile = Profile::TextDisabled }));
    }

    void render_overlay(Rectangle parent, bool enabled) {
        done.on_click = [this] { modal.close(); };
        done.options.disabled = !amount.value();
        VerticalList form({ .gap = 16.0f, .align = Align::Stretch },
            BoldText("Invoice " + invoice.formatted_number(), { .size = TextSize::Title }),
            Divider{},
            Grid({ .min_column_width = 180.0f, .gap_x = 12.0f, .gap_y = 12.0f },
                caption(Lucide::user_round, "Customer"), customer,
                caption(Lucide::briefcase_business, "Service"), service,
                caption(Lucide::badge_check, "Status"), status,
                caption(Lucide::banknote, "Amount"), amount,
                caption(Lucide::clock, "Issued at"),
                Text(invoice.issued_at.empty() ? "-" : invoice.issued_at, { .profile = Profile::TextDisabled })),
            Divider{}, VerticalList({ .align = Align::End }, done));
        modal.render_overlay(parent, form, enabled);
    }
};

} // namespace demo
