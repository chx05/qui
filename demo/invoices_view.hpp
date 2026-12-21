#pragma once

#include "../qui.hpp"
#include "invoice_card.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <deque>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

inline constexpr float page_padding = 16.0f;

struct InvoiceMask {
    const char* name;
    Child (*make_card)(Invoice&, InvoiceCardOptions);
};

inline constexpr InvoiceMask invoice_masks[] = {
    { "Base", [](Invoice& invoice, InvoiceCardOptions opts) {
        return make_child(InvoiceCard(invoice, std::move(opts)));
    } },
    { "Detailed", [](Invoice& invoice, InvoiceCardOptions opts) {
        return make_child(DetailedInvoiceCard(invoice, std::move(opts)));
    } },
};

inline ComboBox invoice_mask_selector() {
    std::vector<Label> labels;
    for (const auto& mask : invoice_masks) labels.emplace_back(mask.name);
    return ComboBox(std::move(labels));
}

inline bool matches_invoice(const Invoice& invoice, std::string_view query) {
    if (query.empty()) return true;
    const auto equal = [](unsigned char a, unsigned char b) {
        return std::tolower(a) == std::tolower(b);
    };
    const auto contains = [&](std::string_view field) {
        return std::search(field.begin(), field.end(), query.begin(), query.end(), equal) != field.end();
    };
    // Match status from the start so "paid" doesn't also find "unpaid".
    const std::string_view status = invoice.status_label();
    return (query.size() <= status.size() && std::equal(query.begin(), query.end(), status.begin(), equal))
        || contains(invoice.formatted_number()) || contains(invoice.service) || contains(invoice.currency)
        || contains(invoice.customer) || contains(invoice.issued_at)
        || contains(format_price(invoice.price, invoice.currency))
        || contains(std::format("{:.2f}", invoice.price)) || contains(std::format("{}", invoice.price));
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

    Child controls(ComboBox& masks, float width) const {
        Badge paid(std::to_string(paid_count) + " Paid \xE2\x80\xA2 " + format_price(paid_total, currency),
            { .profile = Profile::Success });
        Badge unpaid(std::to_string(unpaid_count) + " Unpaid \xE2\x80\xA2 " + format_price(unpaid_total, currency),
            { .profile = Profile::Warning });
        const float gap = 8.0f * g_ctx.dpi_scale;
        const float badges = paid.measure(width, 0).width + gap + unpaid.measure(width, 0).width;
        if (badges > width)
            return make_child(VerticalList({ .gap = 8.0f }, masks, std::move(paid), std::move(unpaid)));
        if (badges + gap + masks.measure(width, 0).width > width)
            return make_child(VerticalList({ .gap = 8.0f }, masks,
                HorizontalList({ .gap = 8.0f, .align = Align::Center }, std::move(paid), std::move(unpaid))));
        return make_child(HorizontalList({ .gap = 8.0f, .align = Align::Center },
            masks, std::move(paid), std::move(unpaid)));
    }
};

struct InvoicesViewOptions {
    std::string title = "Invoices";
    float min_card_width = 280.0f;
    float gap = 16.0f;
    bool toggle_on_click = true;
    invoice_callback_t on_card_click;
    unsigned search_debounce_ms = 500;
    bool search_require_enter = false;
};

struct InvoicesView : Component {
    InvoicesViewOptions options;
    ComboBox masks = invoice_mask_selector();
    SearchBox search;
    ScrollableGrid cards;

    explicit InvoicesView(std::vector<Invoice> invoices = {}, InvoicesViewOptions opts = {})
        : options(std::move(opts)),
        search({ .hint = options.search_require_enter ? "Search invoices (Enter)" : "Search invoices",
            .width = 280.0f, .leading_icon = to_icon_codepoint(Lucide::search),
            .debounce_ms = options.search_debounce_ms, .require_enter = options.search_require_enter }),
        cards({ .min_column_width = options.min_card_width, .gap_x = options.gap, .gap_y = options.gap,
            .padding = page_padding, .virtualize_rows = true }) {
        set_invoices(std::move(invoices));
    }

    bool expands_x() const override { return true; }
    bool expands_y() const override { return true; }

    void set_invoices(std::vector<Invoice> invoices) {
        store->menu.menu.close();
        cards.clear();
        store->rows.clear();
        cards.scroll.scroll_y = 0;
        store->dirty = true;
        for (auto& inv : invoices) add_invoice(std::move(inv));
        refresh();
    }

    void add_invoice(Invoice inv) {
        store->rows.push_back({ std::move(inv), {} });
        store->dirty = true;
    }

    void invalidate_invoices() {
        store->dirty = true;
        cards.grid().invalidate_layout();
    }

    const InvoiceTotals& refresh() {
        const bool mask_changed = mask_index != masks.selected_index();
        const bool filter_changed = filter != search.query();
        if (!store->dirty && !mask_changed && !filter_changed) return totals;

        if (filter_changed || mask_changed) cards.scroll.scroll_y = 0;
        mask_index = masks.selected_index();
        filter = search.query();
        // A status toggle without a filter only needs new totals. Keep the cached row layout.
        const bool rebuild = mask_changed || filter_changed || !filter.empty()
            || cards.grid().children.size() != store->rows.size();
        if (rebuild) {
            cards.clear();
            cards.grid().children.reserve(store->rows.size());
        }
        totals = {};
        const auto make_card = invoice_masks[mask_index].make_card;
        for (auto& row : store->rows) {
            if (mask_changed) row.card = {};
            if (!matches_invoice(row.invoice, filter)) continue;
            if (rebuild) {
                if (!row.card) row.card = make_card(row.invoice, card_options());
                cards.add(*row.card);
            }
            totals.add(row.invoice);
        }
        store->dirty = false;
        return totals;
    }

    LayoutSize measure(float available_w, float available_h) override {
        return { available_w, available_h };
    }

    void render(Rectangle bounds) override {
        const float width = bounds.width - 2.0f * page_padding * g_ctx.dpi_scale;
        PageHeader header({ .title = options.title, .wrap = true, .align = Align::End }, search);
        header.below_title = refresh().controls(masks, width);
        VerticalList inset({ .padding_x = page_padding }, header);
        VerticalList layout({ .gap = 12.0f, .align = Align::Stretch }, inset);
        if (cards.grid().children.empty()) {
            layout.add(VerticalList({ .padding = page_padding },
                Text(filter.empty() ? "No invoices" : "No matching invoices", { .profile = Profile::TextDisabled })));
        }
        else layout.add(cards);
        layout.render(bounds);
        store->menu.render();
    }

private:
    // The grid borrows cards. Each card borrows its record, including across appends and TabView moves.
    struct Row {
        Invoice invoice;
        Child card;
    };
    struct Store {
        InvoiceMenu menu;
        std::deque<Row> rows;
        bool dirty = true;
    };
    std::unique_ptr<Store> store = std::make_unique<Store>();
    InvoiceTotals totals;
    std::string filter;
    std::size_t mask_index = 0;

    InvoiceCardOptions card_options() {
        auto callback = options.on_card_click;
        if (options.toggle_on_click) {
            callback = [data = store.get(), notify = std::move(callback)](const Invoice& invoice) {
                data->dirty = true;
                if (notify) notify(invoice);
            };
        }
        return { options.toggle_on_click, std::move(callback), &store->menu };
    }
};

} // namespace demo
