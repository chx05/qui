#pragma once

#include "../qui.hpp"

#include <functional>
#include <string>
#include <utility>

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
    std::string issued_at;

    std::string formatted_number() const {
        return (!number.empty() && number.front() == '#') ? number : "#" + number;
    }

    const char* status_label() const {
        return status == InvoiceStatus::Paid ? "Paid" : "Unpaid";
    }
};

using invoice_callback_t = std::function<void(const Invoice&)>;

struct InvoiceMenu {
    ContextMenu menu = {
        ContextMenuItem(IconedText(Lucide::copy, "Copy invoice number"), "number"),
        ContextMenuItem(IconedText(Lucide::banknote, "Copy amount"), "amount")
    };
    std::string number;
    std::string amount;

    void show(const Invoice& invoice) {
        number = invoice.number;
        amount = format_price(invoice.price, invoice.currency);
        menu.open_at(GetMousePosition());
    }

    void render() {
        menu.render();
        if (auto choice = menu.take_selection()) {
            if (choice->key == "number") SetClipboardText(number.c_str());
            if (choice->key == "amount") SetClipboardText(amount.c_str());
        }
    }
};

struct InvoiceCardOptions {
    bool toggle_on_click = true;
    invoice_callback_t on_click;
    InvoiceMenu* context_menu = nullptr;
};

struct InvoiceCard : Card {
    Invoice& invoice;
    InvoiceCardOptions inv_options;

    explicit InvoiceCard(Invoice& inv, InvoiceCardOptions opts = {})
        : Card({
              .hover_cursor = (opts.toggle_on_click || opts.on_click)
                  ? MOUSE_CURSOR_POINTING_HAND
                  : MOUSE_CURSOR_DEFAULT,
              .accent_profile = status_profile_for(inv.status),
            }),
        invoice(inv),
        inv_options(std::move(opts)) {}

    void on_hover() override {
        Card::on_hover();
        const Rgba badge_color = g_style.color(profile_to_color_slot(status_profile()));
        draw_border = Rgba::lerp(draw_border, badge_color, hover_anim);
    }

    void on_click() override {
        if (inv_options.toggle_on_click) {
            invoice.status = (invoice.status == InvoiceStatus::Paid)
                ? InvoiceStatus::Unpaid
                : InvoiceStatus::Paid;
            options.accent_profile = status_profile();
        }
        if (inv_options.on_click) inv_options.on_click(invoice);
    }

    void on_right_click() override {
        if (inv_options.context_menu) inv_options.context_menu->show(invoice);
    }

    LayoutSize measure_content(float available_w, float available_h) override {
        return with_layout([&](VerticalList& body) {
            return body.measure(available_w, available_h);
            });
    }

    void render_content(Rectangle inner) override {
        with_layout([&](VerticalList& body) {
            body.render(inner);
            });
    }

protected:
    static IconedText detail_row(Lucide icon, const std::string& value) {
        return IconedText(icon, value.empty() ? "-" : value,
            { .profile = Profile::TextDisabled, .size = TextSize::Regular, .wrap = true });
    }

    virtual VerticalList details() const {
        return VerticalList({ .gap = 6.0f, .align = Align::Stretch },
            detail_row(Lucide::briefcase_business, invoice.service),
            detail_row(Lucide::user_round, invoice.customer));
    }

private:
    static Profile status_profile_for(InvoiceStatus status) {
        return (status == InvoiceStatus::Paid) ? Profile::Success : Profile::Warning;
    }

    Profile status_profile() const {
        return status_profile_for(invoice.status);
    }

    template <typename Fn>
    decltype(auto) with_layout(Fn&& fn) const {
        Text num_text(invoice.formatted_number(), { .size = TextSize::SuperRegular, .bold = true });
        Badge status_badge(invoice.status_label(), { .profile = status_profile(), .dot = true });
        auto fields = details();
        Divider divider;
        Text amount_label("Amount", { .profile = Profile::TextDisabled, .size = TextSize::Regular });
        BoldText price_text(format_price(invoice.price, invoice.currency), { .size = TextSize::Title });

        SplitRow header(num_text, status_badge, { .gap = 8.0f, .align = Align::Center });
        SplitRow footer(amount_label, price_text, { .gap = 8.0f, .align = Align::Center });
        VerticalList body({ .gap = 12.0f, .align = Align::Stretch },
            header, fields, Spacer::flex(), divider, footer);
        return fn(body);
    }
};

struct DetailedInvoiceCard : InvoiceCard {
    using InvoiceCard::InvoiceCard;

protected:
    VerticalList details() const override {
        auto fields = InvoiceCard::details();
        fields.add(detail_row(Lucide::clock, invoice.issued_at));
        return fields;
    }
};

} // namespace demo
