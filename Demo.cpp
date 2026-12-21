#include "qui.hpp"


// Export from one translation unit in the executable. Define QUI_SYSTEM_GPU
// to leave adapter selection entirely to Windows and the driver.
#if defined(_WIN32) && !defined(QUI_SYSTEM_GPU)
extern "C" {
    __declspec(dllexport) DWORD NvOptimusEnablement = 1;
}
#endif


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
    Invoice invoice;
    InvoiceCardOptions inv_options;
    invoice_callback_t on_inv_click;

    explicit InvoiceCard(Invoice inv, InvoiceCardOptions opts = {})
        : Card({
              .hover_cursor = (opts.toggle_on_click || opts.on_click)
                  ? MOUSE_CURSOR_POINTING_HAND
                  : MOUSE_CURSOR_DEFAULT,
              .accent_profile = status_profile_for(inv.status),
            }),
        invoice(std::move(inv)),
        inv_options(std::move(opts)) {
        on_inv_click = std::move(inv_options.on_click);
        inv_options.on_click = {};
    }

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
        if (on_inv_click) on_inv_click(invoice);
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

private:
    static Profile status_profile_for(InvoiceStatus status) {
        return (status == InvoiceStatus::Paid) ? Profile::Success : Profile::Warning;
    }

    std::string formatted_number() const {
        return (!invoice.number.empty() && invoice.number.front() == '#')
            ? invoice.number
            : ("#" + invoice.number);
    }

    const char* status_label() const {
        return (invoice.status == InvoiceStatus::Paid) ? "Paid" : "Unpaid";
    }

    Profile status_profile() const {
        return status_profile_for(invoice.status);
    }

    template <typename Fn>
    decltype(auto) with_layout(Fn&& fn) const {
        Text num_text(formatted_number(), { .size = TextSize::SuperRegular, .bold = true });
        Badge status_badge(status_label(), { .profile = status_profile(), .dot = true });
        Text service_text(invoice.service, { .profile = Profile::TextDisabled, .size = TextSize::Regular, .wrap = true });
        Divider divider;
        Text amount_label("Amount", { .profile = Profile::TextDisabled, .size = TextSize::Regular });
        BoldText price_text(format_price(invoice.price, invoice.currency), { .size = TextSize::Title });

        SplitRow header(num_text, status_badge, { .gap = 8.0f, .align = Align::Center });
        SplitRow footer(amount_label, price_text, { .gap = 8.0f, .align = Align::Center });
        VerticalList body({ .gap = 12.0f, .align = Align::Stretch },
            header, service_text, Spacer::flex(), divider, footer);
        return fn(body);
    }
};


struct InvoicesViewOptions {
    std::string title = "Invoices";
    std::string subtitle = "Click to toggle status. Right-click to copy details.";
    float min_card_width = 280.0f;
    float gap = 16.0f;
    bool toggle_on_click = true;
    invoice_callback_t on_card_click;
};

struct InvoicesView : Component {
    InvoicesViewOptions options;
    ScrollView scroll;

private:
    struct Totals {
        int paid_count = 0, unpaid_count = 0;
        double paid_total = 0.0, unpaid_total = 0.0;
        std::string currency = "$";
        bool dirty = true;
    };
    // Stable across moves into TabView. Recompute only after data changes.
    std::shared_ptr<Totals> totals = std::make_shared<Totals>();
    // One stable menu for all cards, even when the grid skips off-screen rows.
    std::unique_ptr<InvoiceMenu> invoice_menu = std::make_unique<InvoiceMenu>();

public:
    explicit InvoicesView(std::vector<Invoice> invoices = {}, InvoicesViewOptions opts = {})
        : options(std::move(opts)),
        scroll(Grid(GridOptions{
            .min_column_width = options.min_card_width,
            .gap_x = options.gap,
            .gap_y = options.gap,
            .padding = 16.0f,
            .expand_x = true,
            .virtualize_rows = true
            })) {
        set_invoices(std::move(invoices));
    }

    bool expands_x() const override { return true; }
    bool expands_y() const override { return true; }

    // For callers that modify the cards in place instead of using set_invoices.
    void invalidate_invoices() {
        totals->dirty = true;
        grid().invalidate_layout();
    }

    void set_invoices(std::vector<Invoice> invoices) {
        invoice_menu->menu.close();
        grid().clear();
        totals->dirty = true;
        grid().children.reserve(invoices.size());
        for (auto& inv : invoices) add_invoice(std::move(inv));
    }

    void add_invoice(Invoice inv) {
        totals->dirty = true;
        auto callback = options.on_card_click;
        if (options.toggle_on_click) {
            callback = [state = totals, notify = std::move(callback)](const Invoice& invoice) {
                state->dirty = true;
                if (notify) notify(invoice);
                };
        }
        grid().add(InvoiceCard(std::move(inv), {
            .toggle_on_click = options.toggle_on_click,
            .on_click = std::move(callback),
            .context_menu = invoice_menu.get()
            }));
    }

    LayoutSize measure(float available_w, float available_h) override {
        return { available_w, available_h };
    }

    void render(Rectangle bounds) override {
        if (totals->dirty) {
            Totals next;
            for (const auto& child : grid().children) {
                if (!child) continue;
                const auto& inv = static_cast<const InvoiceCard*>(child.get())->invoice;
                if (next.paid_count + next.unpaid_count == 0) next.currency = inv.currency;
                if (inv.status == InvoiceStatus::Paid) {
                    ++next.paid_count;
                    next.paid_total += inv.price;
                }
                else {
                    ++next.unpaid_count;
                    next.unpaid_total += inv.price;
                }
            }
            next.dirty = false;
            *totals = std::move(next);
        }
        const auto& t = *totals;

        BoldText title_text(options.title, { .size = TextSize::SuperTitle });
        Text subtitle_text(options.subtitle, { .profile = Profile::TextDisabled, .size = TextSize::Regular });
        VerticalList heading({ .gap = 4.0f }, title_text);
        if (!options.subtitle.empty()) heading.add(subtitle_text);

        Badge paid_badge(std::to_string(t.paid_count) + " Paid \xE2\x80\xA2 " + format_price(t.paid_total, t.currency),
            { .profile = Profile::Success });
        Badge unpaid_badge(std::to_string(t.unpaid_count) + " Unpaid \xE2\x80\xA2 " + format_price(t.unpaid_total, t.currency),
            { .profile = Profile::Warning });
        HorizontalList stats({ .gap = 8.0f, .align = Align::Center }, paid_badge, unpaid_badge);

        HorizontalList header({ .gap = 12.0f, .align = Align::Center },
            heading, Spacer::flex(), stats);
        Divider divider;

        VerticalList layout({ .gap = 12.0f, .align = Align::Stretch }, header, divider, scroll);
        layout.render(bounds);
        invoice_menu->render();
    }

private:
    Grid& grid() { return *static_cast<Grid*>(scroll.content.get()); }
    const Grid& grid() const { return *static_cast<const Grid*>(scroll.content.get()); }
};


#ifdef _WIN32
// Run Demo.exe --benchmark to time a scrolling invoice panel without the login UI.
static int benchmark_invoices() {
    if (!IsWindowReady() || !g_ctx.fonts.regular) return 1;
    detail::center_window_on_current_monitor(1500, 900);
    std::printf("Renderer %s, %dx%d, scale %.2f\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
        GetRenderWidth(), GetRenderHeight(), g_ctx.dpi_scale);

    for (int count : { 21, 1000, 10000 }) {
        std::vector<Invoice> data;
        data.reserve(count);
        for (int i = 0; i < count; ++i) {
            data.push_back({ "INV-" + std::to_string(1042 + i),
                i % 4 ? "Mobile App UI Kit" : "Web Application Development", 1450.0,
                i % 3 ? InvoiceStatus::Unpaid : InvoiceStatus::Paid });
        }
        InvoicesView view(std::move(data));
        Window panel({ .mode = WindowMode::Panel, .topbar_height = 60.0f }, view);
        bool stop = false;
        auto frame = [&](int i) {
            view.scroll.scroll_y = std::fmod(i * 5.0f, std::max(1.0f, view.scroll.content_h - 600.0f));
            BeginDrawing();
            ClearBackground(BLANK);
            panel.render_frame(1, 1, 1, nullptr, [&]() { stop = true; });
            EndDrawing();
            return !stop && !detail::should_close_app();
            };

        const double cold = GetTime();
        if (!frame(0)) return 0;
        const double first_ms = (GetTime() - cold) * 1000;
        for (int i = 0; i < 8; ++i) if (!frame(i)) return 0;

        std::vector<double> samples;
        samples.reserve(2000);
        const double start = GetTime();
        do {
            const double t = GetTime();
            if (!frame(static_cast<int>(samples.size()))) return 0;
            samples.push_back((GetTime() - t) * 1000);
        } while (samples.size() < 2000 && GetTime() - start < 1.6);
        const double mean_ms = (GetTime() - start) * 1000 / samples.size();
        std::sort(samples.begin(), samples.end());
        const size_t n = samples.size();
        std::printf("%d invoices, %zu frames | first %.3f ms | mean %.3f ms | p95 %.3f ms\n",
            count, n, first_ms, mean_ms, samples[(n * 95 - 1) / 100]);
        std::fflush(stdout);
    }
    return 0;
}
#endif

int main(int argc, char** argv) {

    /*const Colors colors = {
        .bg = { 34, 56, 67 },
        .primary = { 215, 122, 97 },
        .primary_disabled = { 216, 180, 160 },
        .text = { 239, 241, 243 },
        .text_disabled = { 179, 171, 176 },
        .shadow = { 12, 22, 28 },
        .shadow_intensity = 1.2f,
    };*/

    const Colors colors = {
        .bg = { 30, 32, 35 },
        .primary = { 80, 140, 196 },
        .primary_disabled = { 62, 86, 108 },
        .text = { 226, 229, 232 },
        .text_disabled = { 128, 134, 141 },
        .error = { 224, 92, 84 },
        .shadow = { 8, 9, 11, 255 },
        .shadow_intensity = 1.3f,
        .success = { 92, 184, 126 },
        .warning = { 232, 184, 74 },
    };

    App app("Demo", colors, Transition::PopInPopOut, {
        .dpi_scale_mul = 1.25f,
        .regular_font_weight = 0.60f,
        .limit_fps_to_hz = false,
        .layered_window = false
        });

#ifdef _WIN32
    if (argc > 1 && std::strcmp(argv[1], "--benchmark") == 0) return benchmark_invoices();
#endif

    LabeledTextBox textbox_username("Username", { .hint = "name@domain.com" });
    LabeledTextBox textbox_password("Password", { .hint = PASSWORD_HINT, .hide_content = true });
    CheckBox checkbox_remember_me("Remember me");

    auto try_login = [&]() {
        if (textbox_username.content.empty() && textbox_password.content.empty()) {
            app.swap_state("logged_state");
        }
        else {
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

    std::vector<Invoice> invoices_data;
    for (auto i = 0; i < 100; i++)
        invoices_data.push_back({ std::string("INV-") + std::to_string(i), "Something abc", (double)(i % 100), (i % 8 ? InvoiceStatus::Paid : InvoiceStatus::Unpaid) });

    TabView tab_view;
    tab_view.set_fallback(placeholder_tab, [&](const std::string& name) {
        tab_title.content = name;
        tab_description.content = "Viewing " + name +
            " tab content. You can add more tabs via the + button, close them with the 'x', or scroll horizontally when overflowing.";
        });
    tab_view.add("Invoices", InvoicesView(invoices_data));

    auto logout = [&]() {
        textbox_username.clear();
        textbox_password.clear();
        checkbox_remember_me.checked = false;
        app.swap_state("login_state");
        };

    /*VerticalList logged_state_body({ .padding = 5.0f, .gap = 12.0f, .align = Align::Stretch },
        tab_view,
        FpsText()
    );*/

    auto starting_tab = IconedText(Lucide::gauge, "Dashboard");
    TabsList tabs({
        .initial_tabs = { starting_tab },
        .context_menu = {
            starting_tab,
            IconedText(Lucide::users, "Customers"),
            IconedText(Lucide::briefcase_business, "Services"),
            IconedText(Lucide::file_text, "Documents"),
            IconedText(Lucide::receipt_text, "Invoices"),
            ContextMenuFolder(IconedText(Lucide::folder, "Reports"), {
                IconedText(Lucide::chart_line, "Revenue"),
                IconedText(Lucide::chart_pie, "Sales by service"),
                ContextMenuFolder(IconedText(Lucide::folder, "Billing"), {
                    IconedText(Lucide::file_chart_column, "Monthly invoice totals"),
                    IconedText(Lucide::calendar_days, "Overdue invoices"),
                    IconedText(Lucide::chart_column, "Payments by customer")
                })
            }),
            ContextMenuSeparator{},
            ContextMenuItem(IconedText(Lucide::log_out, "Logout", { .color = Rgba{ 220, 82, 82 } }), logout)
        },
        .closable = true,
        .addable = true,
        .on_select = [&](const std::string& tab_name) {
            tab_view.show(tab_name);
        },
        });

    tabs.options.context_menu.max_height = 336.0f;

    app.add_state("login_state",
        Window({ .mode = WindowMode::Card, .width = 280.0f },
            BoldText("Sign In", { .profile = Profile::TextDisabled }),
            login_state_body
        )
    );
    app.add_state("logged_state",
        Window({ .mode = WindowMode::Panel, .topbar_height = 60.0f },
            tabs,
            //logged_state_body
            tab_view
        )
    );

    return app.run("login_state");
}
