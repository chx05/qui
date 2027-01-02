#include "qui.hpp"
#include "demo/inventory_view.hpp"
#include "demo/invoices_view.hpp"
#include "demo/orders_view.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using namespace qui;

using namespace demo;

// Run qui.exe --benchmark to time a scrolling invoice panel without the login UI.
static int benchmark_invoices() {
    using namespace std::chrono;
    if (!g_ctx.fonts.regular) return 1;
    detail::center_window_on_current_monitor(1500, 900);
    std::printf("Renderer %s, %dx%d, scale %.2f\n", detail::renderer_name(),
        GetRenderWidth(), GetRenderHeight(), g_ctx.dpi_scale);

    for (int count : { 21, 1000, 10000 }) {
        std::vector<Invoice> data;
        data.reserve(count);
        for (int i = 0; i < count; ++i) {
            data.push_back({ "INV-" + std::to_string(1042 + i),
                i % 4 ? "Mobile App UI Kit" : "Web Application Development", 1450.0,
                i % 3 ? InvoiceStatus::Unpaid : InvoiceStatus::Paid, "$", "Alex Morgan",
                sys_days{ 2026y/May/12 } + 10h + 30min });
        }
        InvoicesView view(std::move(data));
        Window panel({ .mode = WindowMode::Panel, .topbar_height = 60.0f }, view);
        bool stop = false;
        auto frame = [&](int i) {
            view.cards.scroll.scroll_y = std::fmod(i * 5.0f, std::max(1.0f, view.cards.scroll.content_h - 600.0f));
            panel.render_frame(1, 1, 1, nullptr, [&]() { stop = true; });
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

    if (argc > 1 && std::strcmp(argv[1], "--benchmark") == 0) return benchmark_invoices();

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
    VerticalList placeholder_tab({ .gap = 12.0f, .padding_x = page_padding }, tab_title, tab_description, Spacer::flex());

    std::vector<std::string> services = {
        "Web Development", "Brand Identity", "Mobile App Design", "SEO Audit", "Cloud Hosting"
    };
    struct Recipient {
        std::string name, address, email;
    };
    const Recipient recipients[] = {
        { "Giulia Rossi", "Via Roma 18, Milano", "giulia.rossi@example.com" },
        { "Luca Conti", "Via Dante 7, Torino", "luca.conti@example.com" },
        { "Elena Bianchi", "Via Garibaldi 32, Bologna", "elena.bianchi@example.com" },
        { "Marco Costa", "Via Mazzini 41, Padova", "marco.costa@example.com" },
        { "Sara Greco", "Via Verdi 9, Firenze", "sara.greco@example.com" },
        { "Andrea Ricci", "Via San Felice 24, Verona", "andrea.ricci@example.com" },
    };
    std::vector<std::string> customers;
    for (const auto& recipient : recipients) customers.push_back(recipient.name);
    std::vector<Invoice> invoices_data;
    for (int i = 0; i < 100; ++i) {
        using namespace std::chrono;
        invoices_data.push_back({
            .number = "INV-" + std::to_string(i),
            .service = services[i % std::size(services)],
            .price = static_cast<double>(i),
            .status = i % 8 ? InvoiceStatus::Paid : InvoiceStatus::Unpaid,
            .customer = customers[i % std::size(customers)],
            .issued_at = sys_days{ 2026y/May/1 } + days{ i / 4 } + 9h + (i % 4) * (2h + 15min)
        });
    }

    std::vector<Article> inventory_data = {
        // EAN-13, name, height/width/depth (mm), weight (g), locations (code, free, allocated)
        { "2000000000015", "A5 ruled notebook", 210, 148, 12, 240, {
            { "001.001.001", 20, 5 }, { "001.001.002", 12, 3 }, { "001.001.003", 8, 0 } } },
        { "2000000000022", "Blue ballpoint pen", 145, 12, 10, 9.5, {
            { "001.002.001", 100, 10 }, { "001.002.002", 80, 8 }, { "001.002.003", 60, 4 },
            { "001.002.004", 30, 2 }, { "001.002.005", 20, 1 }, { "001.002.006", 10, 0 } } },
        { "2000000000039", "Adjustable desk lamp", 420, 160, 280, 1250, { { "001.003.001", 1, 0 } } },
        { "2000000000046", "A4 document folder", 320, 240, 25, 175, {
            { "001.004.001", 30, 10 }, { "001.004.002", 30, 3 } } },
        { "2000000000053", "HB pencil", 175, 7, 7, 6, {
            { "002.001.001", 120, 15 }, { "002.001.002", 100, 15 } } },
        { "2000000000060", "Black permanent marker", 140, 18, 18, 22 },
        { "2000000000077", "Cork desk mat", 3, 800, 400, 460, { { "002.003.001", 7, 5 } } },
        { "2000000000084", "Mesh pen holder", 100, 85, 85, 115, {
            { "002.004.001", 20, 0 }, { "002.004.002", 20, 4 } } },
        { "2000000000091", "Desktop stapler", 55, 36, 155, 210, { { "A01.001.001", 24, 0 } } },
        { "2000000000107", "A4 paper ream", 50, 210, 297, 2500, {
            { "A01.002.001", 40, 8 }, { "A01.002.002", 40, 8 } } },
        { "2000000000114", "Yellow sticky notes", 10, 76, 76, 45, {
            { "A01.003.001", 70, 12 }, { "A01.003.002", 60, 12 } } },
        { "2000000000121", "Steel ruler", 2, 310, 30, 72, { { "A01.004.001", 30, 9 } } },
        { "2000000000138", "Laptop stand", 145, 260, 225, 850, {
            { "B01.001.001", 5, 0 }, { "B01.001.002", 0, 3 } } },
        { "2000000000145", "Two-tier letter tray", 130, 255, 340, 620, { { "B01.002.001", 10, 7 } } },
        { "2000000000152", "Whiteboard eraser", 35, 120, 55, 65, { { "B01.003.001", 25, 2 } } },
        { "2000000000169", "Pocket calculator", 118, 70, 9, 58, {
            { "B01.004.001", 15, 3 }, { "B01.004.002", 10, 3 } } },
        { "2000000000176", "Folding bookends", 180, 125, 110, 340, { { "C01.001.001", 0, 6 } } },
        { "2000000000183", "Archive box", 280, 350, 420, 490, {
            { "C01.002.001", 24, 6 }, { "C01.002.002", 24, 6 } } },
    };
    std::vector<Order> orders_data;
    for (int i = 0; i < 100; ++i) {
        using namespace std::chrono;
        const auto& recipient = recipients[i % std::size(recipients)];
        Order order{
            .number = Order::next_code(),
            .status = i % 3 ? OrderStatus::Allocated : OrderStatus::Inactive,
            .received_at = sys_days{ 2026y/May/1 } + days{ i / 4 } + 8h + (i % 4) * 90min,
            .recipient_address = recipient.address,
            .recipient_email = recipient.email,
            .recipient_name = recipient.name,
        };
        if (order.status == OrderStatus::Allocated) order.activated_at = order.received_at + 45min;
        for (int j = 0; j <= i % 10; ++j)
            order.items.push_back({ inventory_data[(i + j) % inventory_data.size()].number, 1u + (i + j) % 8 });
        orders_data.push_back(std::move(order));
    }

    InventoryView inventory(std::move(inventory_data));
    TabView tab_view;
    tab_view.set_fallback(placeholder_tab, [&](const std::string& name) {
        tab_title.content = name;
        tab_description.content = "Viewing " + name +
            " tab content. You can add more tabs via the + button, close them with the 'x', or scroll horizontally when overflowing.";
        });
    tab_view.add("Invoices", InvoicesView(std::move(invoices_data),
        { .customers = std::move(customers), .services = std::move(services) }));
    tab_view.add("Orders", OrdersView(std::move(orders_data), { .inventory = &inventory }));
    tab_view.add("Inventory", inventory);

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
            IconedText(Lucide::shopping_cart, "Orders"),
            IconedText(Lucide::shelving_unit, "Inventory"),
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

    app.add_state("login_state",
        Window({ .mode = WindowMode::Card, .width = 280.0f },
            BoldText("Sign In", { .profile = Profile::TextDisabled }),
            login_state_body
        )
    );
    app.add_state("logged_state",
        Window({ .mode = WindowMode::Panel, .topbar_height = 60.0f },
            VerticalList({ .expand_x = true, .padding_x = page_padding }, tabs),
            tab_view
        )
    );

    return app.run("login_state");
}
