#pragma once

#include "../qui.hpp"
#include "entity_card.hpp"

#include <chrono>
#include <cstddef>
#include <format>
#include <string>

namespace demo {
using namespace qui;

enum class InvoiceStatus {
    Unpaid = 0,
    Paid,
};

struct Invoice {
    std::string number;
    std::string service;
    double price = 0.0;
    InvoiceStatus status = InvoiceStatus::Unpaid;
    std::string currency = "$";
    std::string customer;
    static constexpr auto no_issue_date = std::chrono::sys_seconds::min();
    std::chrono::sys_seconds issued_at = no_issue_date;

    static constexpr auto title = "Invoice";
    static constexpr auto noun = "invoice";
    static constexpr auto plural = "invoices";
    static constexpr StatusOption statuses[] = {
        { "Unpaid", Profile::Warning }, { "Paid", Profile::Success }
    };
    static const auto& copy_fields() {
        static constexpr CopyField<Invoice> fields[] = {
            { Lucide::user_round, "Customer", "customer", [](const Invoice& inv) { return inv.customer; } },
        };
        return fields;
    }

    StatusOption status_info() const { return statuses[static_cast<std::size_t>(status)]; }
    const char* status_label() const { return status_info().label; }
    InvoiceStatus next_status() const {
        return status == InvoiceStatus::Paid ? InvoiceStatus::Unpaid : InvoiceStatus::Paid;
    }

    std::string formatted_number() const { return format_code(number); }
    std::string formatted_issued_at() const {
        return issued_at == no_issue_date ? std::string{} : format_datetime(issued_at);
    }

    std::string to_quoted_row() const {
        return quoted_row({ number, service, std::format("{:.2f}", price), status_label(),
            currency, customer, formatted_issued_at() });
    }
};

using InvoiceMenu = EntityMenu<Invoice>;
using InvoiceCardOptions = EntityCardOptions<Invoice>;

struct InvoiceCard : EntityCard<Invoice> {
    using EntityCard::EntityCard;
    Invoice& invoice = record;

    VerticalList details() const override {
        return VerticalList({ .gap = 6.0f, .align = Align::Stretch },
            detail_row(Lucide::briefcase_business, invoice.service),
            detail_row(Lucide::user_round, invoice.customer));
    }

    Child footer() const override {
        return make_child(Aligned({ .align = Align::End },
            BoldText(format_price(invoice.price, invoice.currency), { .size = TextSize::Title })));
    }
};

struct DetailedInvoiceCard : InvoiceCard {
    using InvoiceCard::InvoiceCard;

    VerticalList details() const override {
        auto fields = InvoiceCard::details();
        fields.add(detail_row(Lucide::clock, invoice.formatted_issued_at()));
        return fields;
    }
};

} // namespace demo
