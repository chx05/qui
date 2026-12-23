#include "../qui.hpp"
#include "../demo/invoice_editor.hpp"
#include "../demo/invoices_view.hpp"
#include "../demo/orders_view.hpp"

#include <cassert>
#include <chrono>
#include <stdexcept>
#include <string_view>

void check_modules(qui::UiContext& context);

static void check_wrapping() {
    GlyphInfo glyphs[] = { { '?', 0, 0, 5 }, { 'a', 0, 0, 5 }, { 0xe9, 0, 0, 5 } };
    Rectangle rects[3]{};
    qui::detail::UiFont font{ .font = { .baseSize = 10, .glyphCount = 3,
        .texture = { .id = 1 }, .recs = rects, .glyphs = glyphs } };
    const auto lines = qui::wrap_text_lines(font, "a a\xc3\xa9" "aaa", 10, 10);
    assert(lines.size() == 4 && lines[0] == "a" && lines[1] == "a\xc3\xa9");
    assert(lines[2] == "aa" && lines[3] == "a");
}

static void check_search() {
    int calls = 0;
    qui::SearchBox search({ .on_search = [&](const std::string&) { ++calls; } });
    search.content = "a";
    search.update(0);
    search.content = "ab";
    search.update(0.25);
    search.update(0.749);
    assert(search.query().empty() && calls == 0);
    search.update(0.75);
    assert(search.query() == "ab" && calls == 1);
    search.content = "abc";
    search.update(1.0, true);
    search.update(2.0);
    assert(search.query() == "abc" && calls == 2);
    search.debounce_ms = 0;
    search.clear();
    search.update(2.1);
    assert(search.query().empty() && calls == 3);
}

static void check_unit_boxes() {
    using namespace qui;
    UnitBox kg(Text("kg"), { .validator = [](std::string_view s) {
        return s.find_first_not_of("0123456789") == std::string_view::npos;
    } });
    UnitBox time{ Icon(Lucide::clock) };
    UnitBox rate(IconedText(Lucide::clock, "hours"));
    assert(kg.unit.text() == "kg" && rate.unit.text() == "hours" && time.unit.measure().width > 0);
    kg.content = "123";
    kg.cursor = 3;
    kg.sel_anchor = 1;
    detail::TextEdit edit{ kg.content, kg.cursor, kg.sel_anchor, kg.blink_timer };
    assert(!edit.replace(1, 3, "5x", kg.options.validator));
    assert(kg.content == "123" && kg.cursor == 3 && kg.sel_anchor == 1 && !edit.text_changed);
    assert(edit.replace(1, 3, "45", kg.options.validator) && kg.content == "145");

    CurrencyBox amount("EUR");
    for (auto text : { "0", "16", "10.", "1.5", "12.34" }) {
        amount.content = text;
        assert(amount.value());
    }
    for (auto text : { "", ".", ".5", "1.234", "1.2.3", "-8", "1,23", "1e2", "6$", " 9", "NaN" }) {
        amount.content = text;
        assert(!amount.value());
    }
    assert(amount.set_value(4.5) && amount.content == "4.50");
    CurrencyBox whole("JPY", { .decimal_places = 0 });
    assert(whole.accepts("42") && !whole.accepts("42."));
    CurrencyBox signed_amount("KWD", { .decimal_places = 3, .allow_negative = true, .max_integer_digits = 4 });
    assert(signed_amount.set_value(-1.125) && signed_amount.value() == -1.125);
    assert(!signed_amount.accepts("12345") && !signed_amount.accepts("1.2345"));
    signed_amount.format.decimal_places = 1;
    assert(!signed_amount.accepts("2.12") && signed_amount.set_value(2.5) && signed_amount.content == "2.5");
}

static void check_date_time_box() {
    using namespace std::chrono;
    using namespace qui;
    const auto leap = sys_days{ 2024y/February/29 } + 23h + 59min + 42s;
    DateTimeBox box;
    assert(box.set_value(leap) && box.content == "2024-02-29 23:59" && box.value() == leap);
    assert(!box.set_value(sys_seconds::min()) && box.value() == leap);
    const sys_seconds first = sys_days{ 1y/January/1 };
    const sys_seconds end = sys_days{ 10000y/January/1 };
    DateTimeBox limits("yyyy-MM-ddThh:mm:ss");
    assert(limits.set_value(first) && limits.content == "0001-01-01T00:00:00" && limits.value() == first);
    assert(limits.set_value(end - 1s) && limits.content == "9999-12-31T23:59:59" && limits.value() == end - 1s);
    assert(!limits.set_value(first - 1s) && !limits.set_value(end));
    for (auto bad : { "2023-02-29 11:00", "1900-02-29 11:00", "2024-04-31 16:00",
        "0000-01-01 10:00", "2026-00-01 11:11", "2026-12-00 11:11", "2026-13-01 11:11",
        "2024-02-29 24:00", "2024-02-29 23:60", "2024/02/29 23:59", "2024-02-29 23:590" }) {
        assert(!box.accepts(bad));
        box.content = bad;
        assert(!box.value());
    }
    box.content = "2024-02-29 23:";
    assert(box.accepts(box.content) && !box.value());
    assert(!box.accepts("2024-13") && !box.accepts("2023-02-29") && !box.accepts("2024-02-29 24"));
    box.content = "2000-02-29 08:15";
    assert(box.value() == sys_days{ 2000y/February/29 } + 8h + 15min + 42s);

    DateTimeBox date("dd/MM/yyyy");
    assert(date.set_value(leap) && date.content == "29/02/2024" && date.value() == leap);
    assert(!date.accepts("31/04/2024"));
    date.content = "01/03/2024";
    assert(date.value() == leap + days{ 1 });
    date.clear();
    assert(!date.value());
    for (char ch : std::string_view("29/02/2024")) {
        assert(date.accepts(date.content + ch));
        date.content += ch;
    }
    assert(date.value() == sys_days{ 2024y/February/29 });
    DateTimeBox zoned("dd/MM/yyyy hh:mm:ss zzz");
    assert(zoned.set_value(leap, 5h + 30min) && zoned.content == "01/03/2024 05:29:42 +05:30");
    assert(zoned.value() == leap);
    zoned.content = "29/02/2024 19:59:42 -04:00";
    assert(zoned.value() == leap);
    for (auto bad : { "29/02/2024 19:59:60 -04:00", "29/02/2024 19:59:42 +14:01",
        "29/02/2024 19:59:42 -00:60", "29/02/2024 19:59:42  00:00" })
        assert(!zoned.accepts(bad));
    DateTimeBox restricted("yyyy-MM-dd", { .validator = [](std::string_view s) { return s.starts_with("2026"); } });
    assert(!restricted.set_value(leap) && restricted.set_value(sys_days{ 2026y/May/1 }));
    for (auto invalid : { "dd/MM/yy", "yyyy-MM-MM", "yyyy-MM-dd ss", "yyyy-MM-dd hh" }) {
        try {
            DateTimeBox malformed(invalid);
            assert(false);
        }
        catch (const std::invalid_argument&) {}
    }
}

static void check_invoices() {
    using namespace demo;
    using namespace std::chrono;
    const Invoice first{ "INV-21", "Design", 1234.5, InvoiceStatus::Unpaid, "EUR",
        "Giulia Rossi", sys_days{ 2026y/May/12 } + 10h + 30min + 5s };
    assert(first.to_quoted_row() ==
        R"("INV-21","Design","1234.50","Unpaid","EUR","Giulia Rossi","2026-05-12 10:30")");
    const Invoice tricky{ "INV-\"2\"", "A\\B\nC\r\tD", 10.0, InvoiceStatus::Paid, "$", "O'Brien \"Jr\"" };
    assert(tricky.to_quoted_row() ==
        R"("INV-\"2\"","A\\B\nC\r\tD","10.00","Paid","$","O'Brien \"Jr\"","")");
    for (auto query : { "#inv-21", "DESIGN", "1234.50", "EUR1,234.50", "unpaid", "eur",
        "rossi", "2026-05-12", "10:30" })
        assert(matches_invoice(first, query));
    assert(!matches_invoice(first, "Paid") && !matches_invoice(first, "0000"));

    InvoicesView initial({ first, { "INV-22", "Support", 32, InvoiceStatus::Paid, "EUR" } },
        { .search_debounce_ms = 100, .search_require_enter = true });
    assert(initial.masks.selected_item()->text() == "Base");
    InvoicesView view(std::move(initial));
    assert(view.search.debounce_ms == 100);
    view.cards.scroll.scroll_y = 150;
    view.search.content = "paid";
    view.search.update(0);
    view.search.update(10);
    assert(view.refresh().unpaid_count == 1 && view.cards.grid().children.size() == 2);
    view.search.update(10, true);
    assert(view.refresh().paid_total == 32 && view.refresh().unpaid_count == 0);
    assert(view.cards.scroll.scroll_y == 0 && view.cards.grid().children.size() == 1);
    auto& card = dynamic_cast<InvoiceCard&>(*view.cards.grid().children.front());
    assert(card.invoice.status == InvoiceStatus::Paid && view.refresh().paid_count == 1);
    view.handle_menu_action(card.invoice, "status");
    assert(view.refresh().paid_count == 0 && view.cards.grid().children.empty());
    view.add_invoice({ "INV-23", "Support", 50, InvoiceStatus::Paid, "EUR" });
    assert(view.refresh().paid_total == 50);
    view.search.clear();
    view.search.update(11);
    assert(view.refresh().unpaid_count == 0);
    view.search.update(11, true);
    assert(view.refresh().unpaid_count == 2 && view.refresh().unpaid_total == 1266.5);
    assert(view.cards.grid().children[1].get() == &card);
    view.search.content = "10:30";
    view.search.update(12, true);
    assert(view.refresh().unpaid_count == 1 && view.cards.grid().children.size() == 1);
    const float base_height = view.cards.grid().measure(400, 500).height;
    view.masks.select(1);
    assert(view.masks.selected_item()->text() == "Detailed");
    assert(view.refresh().unpaid_count == 1 && view.cards.grid().children.size() == 1);
    auto& detailed = dynamic_cast<DetailedInvoiceCard&>(*view.cards.grid().children.front());
    assert(detailed.invoice.customer == first.customer && detailed.invoice.issued_at == first.issued_at);
    assert(view.cards.grid().measure(400, 500).height > base_height);
    assert(detailed.invoice.status == InvoiceStatus::Unpaid);
    view.handle_menu_action(detailed.invoice, "status");
    view.masks.select(0);
    assert(view.refresh().paid_count == 1 && view.refresh().paid_total == first.price);
    assert(view.cards.grid().measure(400, 500).height == base_height);
    auto& invoice = dynamic_cast<InvoiceCard&>(*view.cards.grid().children.front()).invoice;
    view.options.customers = { "Luca Conti", "Giulia Rossi" };
    view.options.services = { "Design", "Support" };
    view.handle_menu_action(invoice, "modify");
    assert(view.editor && view.editor->modal.open);
    auto& editor = *view.editor;
    assert(editor.customer.selected_index() == 1 && editor.service.selected_index() == 0);
    assert(editor.status.selected_item()->text() == "Paid");
    assert(editor.amount.unit.text() == "EUR" && editor.amount.content == "1234.50");
    assert(editor.issued_at.content == "2026-05-12 10:30" && !editor.is_dirty() && !editor.apply_changes());
    editor.amount.content = "1234.5";
    assert(!editor.is_dirty());
    editor.amount.clear();
    assert(editor.is_dirty() && !editor.is_valid());
    editor.customer.select(0);
    editor.service.select(1);
    editor.status.select(0);
    assert(!editor.apply_changes() && invoice.customer == first.customer && invoice.status == InvoiceStatus::Paid);
    editor.amount.content = "10.75";
    editor.issued_at.content = "2026-02-29 12:00";
    assert(!editor.apply_changes() && invoice.issued_at == first.issued_at && invoice.price == first.price);
    editor.issued_at.set_value(first.issued_at);
    assert(editor.apply_changes());
    assert(!editor.is_dirty());
    view.invalidate_invoices();
    assert(invoice.customer == "Luca Conti" && invoice.service == "Support");
    assert(invoice.number == first.number && invoice.price == 10.75 && invoice.currency == first.currency);
    assert(invoice.issued_at == first.issued_at && view.refresh().unpaid_total == 10.75);
    editor.issued_at.content = "2027-01-02 12:00";
    assert(editor.apply_changes() && invoice.issued_at == sys_days{ 2027y/January/2 } + 12h + 5s);
    assert(invoice.issued_at >= first.issued_at && invoice.issued_at - years{ 2 } < first.issued_at + 2s);
    view.invalidate_invoices();
    assert(view.refresh().unpaid_count == 0 && view.cards.grid().children.empty());
    view.confirm_delete(invoice);
    assert(view.confirmation.modal.open && view.pending_delete == &invoice);
    view.delete_invoice(invoice);
    assert(!view.editor && !view.pending_delete && !view.confirmation.modal.open);
    assert(view.refresh().unpaid_count == 0 && view.cards.grid().children.empty());
    view.search.clear();
    view.search.update(13, true);
    assert(view.refresh().unpaid_total == 32 && view.refresh().paid_total == 50);
    view.handle_menu_action(dynamic_cast<InvoiceCard&>(*view.cards.grid().children.front()).invoice, "delete");
    view.set_invoices({});
    assert(!view.pending_delete && !view.confirmation.modal.open);
    assert(view.refresh().paid_count == 0 && view.cards.grid().children.empty());
}

static void check_orders() {
    using namespace demo;
    using namespace std::chrono;
    const auto received = sys_days{ 2026y/May/12 } + 9h + 17min + 42s;
    const Order first{ "ORD-42", OrderStatus::Inactive, received, std::nullopt,
        { { "Pen", 3 }, { "Notebook", 9 } }, "Via Roma 1", "alex@example.com", "Alex" };
    assert(first.items.size() == 2 && first.total_pieces() == 12 && Order{}.total_pieces() == 0);
    assert(first.to_quoted_row() ==
        R"("ORD-42","Inactive","2026-05-12 09:17","","3 x Pen\n9 x Notebook","Via Roma 1","alex@example.com","Alex")");
    for (auto query : { "#ord-42", "INACTIVE", "09:17", "not activated", "Notebook", "roma", "@EXAMPLE", "alex" })
        assert(matches_order(first, query));
    assert(!matches_order(first, "Allocated") && !matches_order(first, "active"));
    OrdersView initial({ first, { "ORD-43", OrderStatus::Allocated, received, received + 1h } },
        { .search_require_enter = true });
    OrdersView view(std::move(initial));
    assert(view.refresh().inactive_count == 1 && view.refresh().allocated_count == 1);
    assert(view.cards.grid().children.size() == 2 && view.masks.selected_item()->text() == "Base");
    auto& base = dynamic_cast<OrderCard&>(*view.cards.grid().children.front());
    assert(base.details().children.size() == 1 && base.order.recipient_name == "Alex");
    const auto footer = base.footer();
    const auto& summary = dynamic_cast<SplitRow&>(*footer);
    assert(dynamic_cast<IconedText&>(*summary.left).content == "2 items");
    assert(dynamic_cast<BoldText&>(*summary.right).content == "12 pieces");
    auto& order = base.order;
    view.search.content = "inactive";
    view.search.update(0, true);
    view.masks.select(1);
    assert(view.refresh().allocated_count == 0 && view.cards.grid().children.size() == 1);
    auto& detailed = dynamic_cast<DetailedOrderCard&>(*view.cards.grid().children.front());
    const auto details = detailed.details();
    assert(details.children.size() == 5 && &detailed.order == &order);
    assert(dynamic_cast<IconedText&>(*details.children.back()).content == Order::not_activated);
    view.handle_menu_action(order, "status");
    assert(view.refresh().inactive_count == 0 && view.cards.grid().children.empty());
    assert(order.status == OrderStatus::Allocated && !order.activated_at);
    view.search.clear();
    view.search.update(1, true);
    assert(view.refresh().allocated_count == 2);

    view.handle_menu_action(order, "modify");
    auto& editor = *view.editor;
    assert(!editor.is_dirty() && editor.is_valid() && editor.fields().children.size() == 6);
    assert(editor.activated_at.allow_empty && editor.activated_at.options.hint == Order::not_activated);
    editor.activated_at.content = "2026-";
    assert(editor.is_dirty() && !editor.is_valid() && !editor.apply_changes());
    editor.recipient_address.content = "Via Dante 7";
    editor.recipient_email.content = "clara@example.com";
    editor.recipient_name.content = "Clara";
    editor.activated_at.content = "2026-05-12 22:54";
    editor.received_at.clear();
    assert(!editor.apply_changes() && order.recipient_name == "Alex" && !order.activated_at);
    editor.received_at.set_value(received);
    assert(editor.apply_changes() && !editor.is_dirty());
    assert(order.received_at == received && matches_order(order, "22:54"));
    assert(order.recipient_name == "Clara" && order.recipient_address == "Via Dante 7");
    assert(order.recipient_email == "clara@example.com" && order.number == first.number);
    assert(order.formatted_items() == first.formatted_items());
    editor.activated_at.clear();
    editor.status.select(0);
    assert(editor.apply_changes() && !order.activated_at && order.status == OrderStatus::Inactive);
    view.invalidate_records();
    assert(view.refresh().inactive_count == 1 && view.refresh().allocated_count == 1);
    view.handle_menu_action(order, "delete");
    assert(view.pending_delete == &order && view.confirmation.message == "Delete order #ORD-42?");
    view.delete_record(order);
    assert(!view.editor && !view.pending_delete && view.refresh().inactive_count == 0);
    assert(view.cards.grid().children.size() == 1);
}

int main() {
    check_modules(qui::g_ctx);
    check_wrapping();
    check_search();
    check_unit_boxes();
    check_date_time_box();
    check_invoices();
    check_orders();

    qui::apply_theme({}, 1.5f);
    const float rounding = qui::get_style().window_rounding;
    qui::push_style_var(qui::StyleVar::WindowRounding, 3.0f);
    assert(qui::get_style().window_rounding == 3.0f);
    qui::pop_style_var();
    assert(qui::get_style().window_rounding == rounding);

    std::string selected;
    qui::TabsList tabs({ .on_select = [&](const std::string& title) { selected = title; } });
    tabs.add_tab("Reports");
    assert(selected == "Reports" && tabs.active_tab_title() == selected);

    qui::SceneTransition scene;
    scene.show("home");
    scene.switch_to("reports", qui::Transition::None);
    assert(scene.current() == "reports" && scene.consume_just_swapped());
    assert(!scene.consume_just_swapped());

    constexpr auto pop = qui::Transition::PopInPopOut;
    for (const int hz : { 30, 60, 144, 240 }) {
        scene.show("home");
        scene.update(0.0f, pop);
        assert(scene.alpha() > 0.0f && !scene.consume_just_swapped());
        for (int i = 0; i < hz; ++i) scene.update(1.0f / hz, pop);
        assert(!scene.is_animating() && scene.alpha() == 1.0f);

        scene.switch_to("reports", pop);
        bool swapped = false;
        for (int i = 0; i < hz && scene.is_animating(); ++i) {
            const float previous = scene.alpha();
            scene.update(1.0f / hz, pop);
            assert(scene.alpha() >= 0.15f);
            if (scene.consume_just_swapped()) {
                assert(!swapped && scene.current() == "reports");
                assert(scene.alpha() < 1.0f);
                swapped = true;
            }
            // The cubic easing can round to 1 before the final tick.
            else if (swapped) assert(scene.alpha() > previous || scene.alpha() == 1.0f);
            else assert(scene.alpha() < previous);
        }
        assert(swapped && !scene.is_animating() && scene.alpha() == 1.0f);
    }
}
