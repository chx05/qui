#include "Lib.hpp"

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
};

using invoice_callback_t = std::function<void(const Invoice&)>;

struct InvoiceCardOptions {
    bool toggle_on_click = true;
    invoice_callback_t on_click;
};

struct InvoiceCard : Component {
    Invoice invoice;
    InvoiceCardOptions options;
    invoice_callback_t on_click;
    float hover_anim = 0.0f;

    explicit InvoiceCard(Invoice inv, InvoiceCardOptions opts = {})
        : invoice(std::move(inv)), options(std::move(opts)) {
        on_click = std::move(options.on_click);
        options.on_click = {};
    }

    LayoutSize measure(float available_w, float /*available_h*/) override {
        const float s = g_ctx.dpi_scale;
        const float pad = g_style.card_padding;
        const float accent_pad = 4.0f * s;
        const float inner_w = std::max(1.0f, available_w - pad * 2.0f - accent_pad);

        Text num_text(formatted_number(), { .size = TextSize::SuperRegular, .bold = true });
        Badge status_badge(status_label(), { .profile = status_profile(), .dot = true });
        Text service_text(invoice.service, { .profile = Profile::TextDisabled, .size = TextSize::Regular, .wrap = true });
        Divider divider;
        Text amount_label("Amount", { .profile = Profile::TextDisabled, .size = TextSize::Regular });
        BoldText price_text(format_price(invoice.price, invoice.currency), { .size = TextSize::Title });

        HorizontalList header({ .gap = 8.0f, .align = Align::Center }, num_text, Spacer::flex(), status_badge);
        HorizontalList footer({ .gap = 8.0f, .align = Align::Center }, amount_label, Spacer::flex(), price_text);
        VerticalList body({ .gap = 12.0f, .align = Align::Stretch },
            header, service_text, Spacer(0.0f, 0.0f, false, true), divider, footer);

        const LayoutSize body_sz = body.measure(inner_w, FLT_MAX);
        return { available_w, body_sz.height + pad * 2.0f };
    }

    void render(Rectangle bounds) override {
        const float s = g_ctx.dpi_scale;
        const float pad = g_style.card_padding;
        const float accent_pad = 4.0f * s;
        const bool interactive = options.toggle_on_click || static_cast<bool>(on_click);

        bool hovered = false;
        bool active = false;
        bool clicked = false;
        if (interactive) {
            clicked = item_behavior(id, is_rect_hovered(bounds), &hovered, &active);
            if (hovered) g_ctx.requested_cursor = MOUSE_CURSOR_POINTING_HAND;
        }
        else {
            hovered = is_rect_hovered(bounds);
        }

        const float dt = std::min(GetFrameTime(), 0.05f);
        hover_anim += ((hovered ? 1.0f : 0.0f) - hover_anim) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
        if (hover_anim < 0.001f) hover_anim = 0.0f;
        if (hover_anim > 0.999f) hover_anim = 1.0f;

        draw_card_surface(bounds, hover_anim, active, -1.0f, status_profile());

        const float shift_y = -2.0f * s * hover_anim + (active ? 1.5f * s : 0.0f);
        const Rectangle inner = {
            bounds.x + pad + accent_pad,
            bounds.y + pad + shift_y,
            std::max(1.0f, bounds.width - pad * 2.0f - accent_pad),
            std::max(1.0f, bounds.height - pad * 2.0f)
        };

        Text num_text(formatted_number(), { .size = TextSize::SuperRegular, .bold = true });
        Badge status_badge(status_label(), { .profile = status_profile(), .dot = true });
        Text service_text(invoice.service, { .profile = Profile::TextDisabled, .size = TextSize::Regular, .wrap = true });
        Divider divider;
        Text amount_label("Amount", { .profile = Profile::TextDisabled, .size = TextSize::Regular });
        BoldText price_text(format_price(invoice.price, invoice.currency), { .size = TextSize::Title });

        HorizontalList header({ .gap = 8.0f, .align = Align::Center }, num_text, Spacer::flex(), status_badge);
        HorizontalList footer({ .gap = 8.0f, .align = Align::Center }, amount_label, Spacer::flex(), price_text);
        VerticalList body({ .gap = 12.0f, .align = Align::Stretch },
            header, service_text, Spacer(0.0f, 0.0f, false, true), divider, footer);
        body.render(inner);

        if (clicked) {
            if (options.toggle_on_click) {
                invoice.status = (invoice.status == InvoiceStatus::Paid)
                    ? InvoiceStatus::Unpaid
                    : InvoiceStatus::Paid;
            }
            if (on_click) on_click(invoice);
        }
    }

private:
    std::string formatted_number() const {
        return (!invoice.number.empty() && invoice.number.front() == '#')
            ? invoice.number
            : ("#" + invoice.number);
    }

    const char* status_label() const {
        return (invoice.status == InvoiceStatus::Paid) ? "Paid" : "Unpaid";
    }

    Profile status_profile() const {
        return (invoice.status == InvoiceStatus::Paid) ? Profile::Success : Profile::Warning;
    }
};


struct InvoicesViewOptions {
    std::string title = "Invoices";
    std::string subtitle = "Click a card to toggle its status";
    float min_card_width = 280.0f;
    float gap = 16.0f;
    bool toggle_on_click = true;
    invoice_callback_t on_card_click;
};

struct InvoicesView : Component {
    InvoicesViewOptions options;
    ScrollView scroll;

    explicit InvoicesView(std::vector<Invoice> invoices = {}, InvoicesViewOptions opts = {})
        : options(std::move(opts)),
        scroll(Grid(GridOptions{
            .min_column_width = options.min_card_width,
            .gap_x = options.gap,
            .gap_y = options.gap,
            .padding = 16.0f,
            .expand_x = true
            })) {
        set_invoices(std::move(invoices));
    }

    bool expands_x() const override { return true; }
    bool expands_y() const override { return true; }

    void set_invoices(std::vector<Invoice> invoices) {
        grid().clear();
        for (auto& inv : invoices) add_invoice(std::move(inv));
    }

    void add_invoice(Invoice inv) {
        grid().add(InvoiceCard(std::move(inv), {
            .toggle_on_click = options.toggle_on_click,
            .on_click = options.on_card_click
            }));
    }

    LayoutSize measure(float available_w, float available_h) override {
        return { available_w, available_h };
    }

    void render(Rectangle bounds) override {
        int paid_count = 0, unpaid_count = 0;
        double paid_total = 0.0, unpaid_total = 0.0;
        std::string currency = "$";
        bool first = true;

        for (const auto& child : grid().children) {
            if (!child) continue;
            const auto& inv = static_cast<const InvoiceCard*>(child.get())->invoice;
            if (first) { currency = inv.currency; first = false; }
            if (inv.status == InvoiceStatus::Paid) { ++paid_count; paid_total += inv.price; }
            else { ++unpaid_count; unpaid_total += inv.price; }
        }

        BoldText title_text(options.title, { .size = TextSize::SuperTitle });
        Text subtitle_text(options.subtitle, { .profile = Profile::TextDisabled, .size = TextSize::Regular });
        VerticalList heading({ .gap = 4.0f }, title_text);
        if (!options.subtitle.empty()) heading.add(subtitle_text);

        Badge paid_badge(std::to_string(paid_count) + " Paid \xE2\x80\xA2 " + format_price(paid_total, currency),
            { .profile = Profile::Success });
        Badge unpaid_badge(std::to_string(unpaid_count) + " Unpaid \xE2\x80\xA2 " + format_price(unpaid_total, currency),
            { .profile = Profile::Warning });
        HorizontalList stats({ .gap = 8.0f, .align = Align::Center }, paid_badge, unpaid_badge);

        HorizontalList header({ .gap = 12.0f, .align = Align::Center },
            heading, Spacer::flex(), stats);
        Divider divider;

        VerticalList layout({ .gap = 12.0f, .align = Align::Stretch }, header, divider, scroll);
        layout.render(bounds);
    }

private:
    Grid& grid() { return *static_cast<Grid*>(scroll.content.get()); }
    const Grid& grid() const { return *static_cast<const Grid*>(scroll.content.get()); }
};


int main() {
    
    const Colors colors = {
        .bg = { 34, 56, 67 },
        .primary = { 215, 122, 97 },
        .disabled_primary = { 216, 180, 160 },
        .text = { 239, 241, 243 },
        .text_disabled = { 219, 211, 216 },
        .shadow = { 12, 22, 28 },
        .shadow_intensity = 1.2f,
    };

    App app("Demo", colors, Transition::PopInPopOut, { .dpi_scale_mul = 1.25f, .regular_font_weight = 0.60f });

    LabeledTextBox textbox_username("Username", { .hint = "name@domain.com" });
    LabeledTextBox textbox_password("Password", { .hint = PASSWORD_HINT, .hide_content = true });
    CheckBox checkbox_remember_me("Remember me");

    auto try_login = [&]() {
        if (textbox_username.content.empty() && textbox_password.content.empty()) {
            app.swap_state("logged_state");
        } else {
            app.error_popup("Incorrect credentials", "Sign In Failed");
        }
    };
    textbox_username.on_submit = try_login;
    textbox_password.on_submit = try_login;

    VerticalList login_state_body({ .padding = 0.0f, .gap = 20.0f },
        textbox_username,
        textbox_password,
        checkbox_remember_me,
        Button("Log In", { .height = 42.0f, .expand_x = true, .on_click = try_login })
    );

    BoldText tab_title("Dashboard", { .size = TextSize::SuperTitle });
    Text tab_description(
        "Viewing Dashboard tab content. You can add more tabs via the + button, close them with the 'x', or scroll horizontally when overflowing.",
        { .size = TextSize::SuperRegular, .wrap = true }
    );
    VerticalList placeholder_tab({ .gap = 12.0f }, tab_title, tab_description, Spacer::flex());

    TabView tab_view;
    tab_view.set_fallback(placeholder_tab, [&](const std::string& name) {
        tab_title.content = name;
        tab_description.content = "Viewing " + name +
            " tab content. You can add more tabs via the + button, close them with the 'x', or scroll horizontally when overflowing.";
        });
    tab_view.add("Invoices", InvoicesView({
        { "INV-1042", "Brand Identity & Logo Design", 1850.00, InvoiceStatus::Paid },
        { "INV-1043", "Web Application Development", 4200.00, InvoiceStatus::Unpaid },
        { "INV-1044", "Cloud Hosting & Maintenance", 320.50, InvoiceStatus::Paid },
        { "INV-1045", "UX Audit & Wireframing", 980.00, InvoiceStatus::Unpaid },
        { "INV-1046", "SEO Optimization Package", 640.00, InvoiceStatus::Paid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        { "INV-1047", "Mobile App UI Kit", 1450.00, InvoiceStatus::Unpaid },
        }));

    auto logout = [&]() {
        textbox_username.clear();
        textbox_password.clear();
        checkbox_remember_me.checked = false;
        app.swap_state("login_state");
        };

    VerticalList logged_state_body({ .padding = 5.0f, .gap = 12.0f, .align = Align::Stretch },
        tab_view
    );

    auto starting_tab = IconedText(Lucide::gauge, "Dashboard");
    TabsList tabs({
        .initial_tabs = { starting_tab },
        .available_tabs = {
            starting_tab,
            IconedText(Lucide::users, "Customers"),
            IconedText(Lucide::briefcase_business, "Services"),
            IconedText(Lucide::file_text, "Documents"),
            IconedText(Lucide::receipt_text, "Invoices")
        },
        .closable = true,
        .addable = true,
        .on_select = [&](const std::string& tab_name) {
            tab_view.show(tab_name);
        },
        });

    app.add_state("login_state",
        Window({ .mode = WindowMode::Card, .width = 280.0f },
            BoldText("Sign In", { .profile = Profile::TextDisabled }),
            login_state_body
        )
    );
    app.add_state("logged_state",
        Window({ .mode = WindowMode::Panel, .topbar_height = 60.0f },
            tabs,
            logged_state_body
        )
    );

    return app.run("login_state");
}
