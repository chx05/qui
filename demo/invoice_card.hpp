#pragma once

#include "../qui.hpp"

#include <chrono>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace demo {
using namespace qui;

enum class InvoiceStatus {
    Unpaid = 0,
    Paid,
};

inline std::string quote_field(std::string_view value) {
    std::string out;
    out.reserve(value.size() + 2);
    out.push_back('"');
    for (char ch : value) {
        switch (ch) {
        case '\\': out += "\\\\"; break;
        case '"':  out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:   out.push_back(ch); break;
        }
    }
    out.push_back('"');
    return out;
}

struct Invoice {
    std::string number;
    std::string service;
    double price = 0.0;
    InvoiceStatus status = InvoiceStatus::Unpaid;
    std::string currency = "$";
    std::string customer;
    static constexpr auto no_issue_date = std::chrono::sys_seconds::min();
    std::chrono::sys_seconds issued_at = no_issue_date;

    std::string formatted_issued_at() const {
        static const DateTimeFormat format;
        return issued_at == no_issue_date ? std::string{} : format.format(issued_at);
    }

    std::string formatted_number() const {
        return (!number.empty() && number.front() == '#') ? number : "#" + number;
    }

    const char* status_label() const {
        return status == InvoiceStatus::Paid ? "Paid" : "Unpaid";
    }

    std::string to_quoted_row() const {
        const std::string price_text = std::format("{:.2f}", price);
        const std::string issued_text = formatted_issued_at();
        std::string out;
        for (const std::string_view field : {
            std::string_view(number),
            std::string_view(service),
            std::string_view(price_text),
            std::string_view(status_label()),
            std::string_view(currency),
            std::string_view(customer),
            std::string_view(issued_text),
        }) {
            if (!out.empty()) out.push_back(',');
            out += quote_field(field);
        }
        return out;
    }
};

struct InvoiceMenu {
    ContextMenu menu;
    Invoice* target = nullptr;

    void show(Invoice& invoice) {
        target = &invoice;
        const bool paid = invoice.status == InvoiceStatus::Paid;
        menu = ContextMenu{
            ContextMenuFolder(IconedText(Lucide::copy, "Copy"), {
                ContextMenuItem(IconedText(Lucide::hash, "Code"), "number"),
                ContextMenuItem(IconedText(Lucide::user_round, "Customer"), "customer"),
                ContextMenuItem(IconedText(Lucide::clipboard_list, "All"), "all")
            }),
            ContextMenuSeparator{},
            ContextMenuItem(IconedText(paid ? Lucide::circle_minus : Lucide::circle_check,
                paid ? "Mark as Unpaid" : "Mark as Paid"), "status"),
            ContextMenuItem(IconedText(Lucide::pencil, "Modify"), "modify"),
            ContextMenuSeparator{},
            ContextMenuItem(IconedText(Lucide::trash_2, "Delete", { .profile = Profile::Error }), "delete")
        };
        menu.open_at(GetMousePosition());
    }
};

struct InvoiceCardOptions {
    InvoiceMenu* context_menu = nullptr;
};

struct InvoiceCard : Card {
    Invoice& invoice;
    InvoiceCardOptions inv_options;

    explicit InvoiceCard(Invoice& inv, InvoiceCardOptions opts = {})
        : Card({ .accent_profile = status_profile_for(inv.status) }),
        invoice(inv),
        inv_options(std::move(opts)) {}

    void on_hover() override {
        Card::on_hover();
        const Rgba badge_color = g_style.color(profile_to_color_slot(status_profile()));
        draw_border = Rgba::lerp(draw_border, badge_color, hover_anim);
    }

    void render(Rectangle bounds) override {
        options.accent_profile = status_profile();
        Card::render(bounds);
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
        //Text amount_label("Amount", { .profile = Profile::TextDisabled, .size = TextSize::Regular });
        BoldText price_text(format_price(invoice.price, invoice.currency), { .size = TextSize::Title });

        SplitRow header(num_text, status_badge, { .gap = 8.0f, .align = Align::Center });
        //SplitRow footer(amount_label, price_text, { .gap = 8.0f, .align = Align::Center });
        VerticalList body({ .gap = 12.0f, .align = Align::Stretch },
            header, fields, Spacer::flex(), divider, Aligned({ .align = Align::End }, price_text));
        return fn(body);
    }
};

struct DetailedInvoiceCard : InvoiceCard {
    using InvoiceCard::InvoiceCard;

protected:
    VerticalList details() const override {
        auto fields = InvoiceCard::details();
        fields.add(detail_row(Lucide::clock, invoice.formatted_issued_at()));
        return fields;
    }
};

} // namespace demo
