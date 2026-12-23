#pragma once

#include "../qui.hpp"
#include "entity_editor.hpp"
#include "invoice_card.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

struct InvoiceEditor : EntityEditor<Invoice> {
    Invoice& invoice;
    ComboBox customer, service;
    CurrencyBox amount;
    std::optional<double> initial_amount;
    UtcDateTimeBox issued_at;

    InvoiceEditor(Invoice& inv, const std::vector<std::string>& customers,
        const std::vector<std::string>& services)
        : EntityEditor(inv), invoice(inv), customer(selector(customers, inv.customer)),
        service(selector(services, inv.service)),
        amount(Text(inv.currency, { .profile = Profile::TextDisabled, .bold = true })),
        issued_at(inv.issued_at, inv.issued_at == Invoice::no_issue_date) {
        amount.options.hint = "Enter an amount";
        amount.set_value(inv.price);
        initial_amount = amount.value();
    }

    VerticalList fields() override {
        return VerticalList({ .gap = 12.0f, .align = Align::Stretch },
            field(Lucide::user_round, "Customer", customer),
            field(Lucide::briefcase_business, "Service", service),
            field(Lucide::badge_check, "Status", status),
            field(Lucide::banknote, "Amount", amount),
            field(Lucide::clock, "Issued at", issued_at));
    }

    bool fields_changed() const override {
        return customer.selected_item()->text() != invoice.customer
            || service.selected_item()->text() != invoice.service
            || amount.value() != initial_amount
            || (invoice.issued_at == Invoice::no_issue_date
                ? !issued_at.content.empty() : issued_at.value() != invoice.issued_at);
    }

    bool is_valid() const override { return amount.is_valid() && issued_at.is_valid(); }

    void save_fields() override {
        invoice.customer = customer.selected_item()->text();
        invoice.service = service.selected_item()->text();
        // Editing another field must not round a stored price to display precision.
        const auto price = amount.value();
        if (price != initial_amount) invoice.price = *price;
        initial_amount = price;
        invoice.issued_at = issued_at.value().value_or(Invoice::no_issue_date);
    }
};

} // namespace demo
