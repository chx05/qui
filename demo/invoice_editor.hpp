#pragma once

#include "../qui.hpp"
#include "invoice_card.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

struct InvoiceEditor {
    Invoice& invoice;
    Modal modal{ .width = 320.0f };
    ConfirmModal discard;
    ComboBox customer, service, status;
    CurrencyBox amount;
    std::optional<double> initial_amount;
    DateTimeBox issued_at;
    Button cancel{ "Cancel", { .width = 96.0f, .profile = Profile::Neutral } };
    Button apply{ "Apply", { .width = 96.0f } };
    bool applied = false;

    InvoiceEditor(Invoice& inv, const std::vector<std::string>& customers,
        const std::vector<std::string>& services)
        : invoice(inv), customer(selector(customers, inv.customer)), service(selector(services, inv.service)),
        status({ "Unpaid", "Paid" }, { .selected = static_cast<std::size_t>(inv.status) }),
        amount(Text(inv.currency, { .profile = Profile::TextDisabled, .bold = true })) {
        amount.options.hint = "Enter an amount";
        amount.set_value(inv.price);
        initial_amount = amount.value();
        issued_at.unit = Text("UTC", { .profile = Profile::TextDisabled, .bold = true });
        issued_at.allow_empty = inv.issued_at == Invoice::no_issue_date;
        if (!issued_at.allow_empty) issued_at.set_value(inv.issued_at);
        discard.cancel.label = "Keep editing";
        discard.yes.label = "Discard";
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

    bool is_dirty() const {
        return customer.selected_item()->text() != invoice.customer
            || service.selected_item()->text() != invoice.service
            || status.selected_index() != static_cast<std::size_t>(invoice.status)
            || amount.value() != initial_amount
            || (invoice.issued_at == Invoice::no_issue_date
                ? !issued_at.content.empty() : issued_at.value() != invoice.issued_at);
    }

    bool is_valid() const { return amount.is_valid() && issued_at.is_valid(); }

    bool apply_changes() {
        if (!is_dirty() || !is_valid()) return false;
        invoice.customer = customer.selected_item()->text();
        invoice.service = service.selected_item()->text();
        invoice.status = static_cast<InvoiceStatus>(status.selected_index());
        // Editing another field must not round a stored price to display precision.
        const auto price = amount.value();
        if (price != initial_amount) invoice.price = *price;
        initial_amount = price;
        invoice.issued_at = issued_at.value().value_or(Invoice::no_issue_date);
        return true;
    }

    void request_cancel() {
        if (is_dirty()) discard.show("Discard changes?", "Your changes to this invoice will be lost.");
        else modal.close();
    }

    template <typename T>
    static VerticalList field(Lucide icon, const char* name, T&& control) {
        return VerticalList({ .gap = 6.0f, .align = Align::Stretch },
            IconedText(icon, name, { .profile = Profile::TextDisabled }),
            std::forward<T>(control));
    }

    // Evaluate the actions after the fields have handled this frame's input.
    struct Footer : SplitRow {
        InvoiceEditor& editor;

        explicit Footer(InvoiceEditor& editor)
            : SplitRow(editor.cancel, editor.apply), editor(editor) {}

        void render(Rectangle bounds) override {
            editor.apply.options.disabled = !editor.is_valid();
            right = editor.is_dirty() ? make_child(editor.apply) : Child{};
            SplitRow::render(bounds);
        }
    };

    bool render_overlay(Rectangle parent, bool enabled) {
        modal.on_escape = cancel.on_click = [this] { request_cancel(); };
        apply.on_click = [this] {
            if (apply_changes()) {
                applied = true;
                modal.close();
            }
        };
        VerticalList form({ .gap = 16.0f, .align = Align::Stretch },
            SplitRow(
                BoldText("Invoice", { .profile = Profile::TextDisabled, .size = TextSize::Title }),
                BoldText(invoice.formatted_number(), { .size = TextSize::Title }),
                { .gap = 8.0f, .align = Align::Center }),
            Divider{},
            VerticalList({ .gap = 12.0f, .align = Align::Stretch },
                field(Lucide::user_round, "Customer", customer),
                field(Lucide::briefcase_business, "Service", service),
                field(Lucide::badge_check, "Status", status),
                field(Lucide::banknote, "Amount", amount),
                field(Lucide::clock, "Issued at", issued_at)),
            Divider{}, Footer(*this));
        modal.render_overlay(parent, form, enabled && !discard.modal.open);
        if (enabled && discard.render_overlay(parent)) modal.close();
        return std::exchange(applied, false);
    }
};

} // namespace demo
