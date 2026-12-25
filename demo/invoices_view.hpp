#pragma once

#include "../qui.hpp"
#include "entity_view.hpp"
#include "invoice_card.hpp"
#include "invoice_editor.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

inline bool matches_invoice(const Invoice& invoice, std::string_view query) {
    const SearchQuery search{ query };
    return search.status(invoice.status_label())
        || search.contains(invoice.formatted_number()) || search.contains(invoice.service)
        || search.contains(invoice.currency) || search.contains(invoice.customer)
        || search.contains(invoice.formatted_issued_at()) || search.contains(format_price(invoice.price, invoice.currency))
        || search.contains(std::format("{:.2f}", invoice.price)) || search.contains(std::format("{}", invoice.price));
}

struct InvoiceTotals {
    int paid_count = 0, unpaid_count = 0;
    double paid_total = 0.0, unpaid_total = 0.0;
    std::string currency = "$";

    void add(const Invoice& invoice) {
        if (paid_count + unpaid_count == 0) currency = invoice.currency;
        if (invoice.status == InvoiceStatus::Paid) {
            ++paid_count;
            paid_total += invoice.price;
        }
        else {
            ++unpaid_count;
            unpaid_total += invoice.price;
        }
    }

    Child controls(ComboBox& masks, float width, std::size_t selected = 0) const {
        return status_controls(masks, width, selected,
            status_counter(Invoice::statuses[1], paid_count, " \xE2\x80\xA2 " + format_price(paid_total, currency)),
            status_counter(Invoice::statuses[0], unpaid_count, " \xE2\x80\xA2 " + format_price(unpaid_total, currency)));
    }
};

using InvoiceMask = EntityMask<Invoice>;

struct InvoicesViewOptions {
    using Record = Invoice;
    using Editor = InvoiceEditor;
    using Totals = InvoiceTotals;
    static constexpr InvoiceMask masks[] = {
        InvoiceMask::make<InvoiceCard>("Base"),
        InvoiceMask::make<DetailedInvoiceCard>("Detailed"),
    };
    static constexpr auto matches = matches_invoice;

    std::string title = "Invoices";
    float min_card_width = 280.0f;
    float gap = 16.0f;
    std::vector<std::string> customers, services;
    unsigned search_debounce_ms = 500;
    bool search_require_enter = false;

    void open_editor(std::optional<InvoiceEditor>& editor, Invoice& invoice) const {
        editor.emplace(invoice, customers, services);
    }
};

struct InvoicesView : EntityView<InvoicesViewOptions> {
    using EntityView::EntityView;

    void set_invoices(std::vector<Invoice> invoices) { set_records(std::move(invoices)); }
    void add_invoice(Invoice invoice) { add_record(std::move(invoice)); }
    void delete_invoice(const Invoice& invoice) { delete_record(invoice); }
    void invalidate_invoices() { invalidate_records(); }
};

} // namespace demo
