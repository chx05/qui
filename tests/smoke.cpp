#include "../qui.hpp"
#include "../demo/inventory_view.hpp"
#include "../demo/invoice_editor.hpp"
#include "../demo/invoices_view.hpp"
#include "../demo/orders_view.hpp"

#include <cassert>
#include <chrono>
#include <stdexcept>
#include <string_view>

void check_modules(qui::UiContext& context);

static void check_wrapping() {
    qui::detail::UiFont font{ .pt_size = 10, .pixels = 10 };
    for (int cp : { 63, 32, 97, 0xe9 }) font.glyphs[cp].advance = 5;
    const auto lines = qui::wrap_text_lines(font, "a a\xc3\xa9" "aaa", 10, 10);
    assert(lines.size() == 4 && lines[0] == "a" && lines[1] == "a\xc3\xa9");
    assert(lines[2] == "aa" && lines[3] == "a");
}

static void check_backend() {
    using namespace qui;
    using namespace qui::detail;
    for (int cp : { 65, 0xe9, 0x2022, 0x1f642 }) {
        int count, read;
        const char* text = CodepointToUTF8(cp, &count);
        assert(GetCodepointNext(text, &read) == cp && read == count);
    }
    int read;
    assert(GetCodepointNext("\xf0\x9f", &read) == '?' && read == 1);

    g_bk.key(KEY_LEFT, true);
    g_bk.button(MOUSE_BUTTON_LEFT, true);
    g_bk.clear_events();
    assert(IsKeyDown(KEY_LEFT) && !IsKeyPressed(KEY_LEFT));
    assert(IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
    g_bk.key(KEY_LEFT, true, true);
    assert(IsKeyPressedRepeat(KEY_LEFT));
    g_bk.release_input();
    assert(!IsKeyDown(KEY_LEFT) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT));

    g_bk.width = g_bk.fb_width = 400;
    g_bk.height = g_bk.fb_height = 300;
    begin_ui_frame();
    draw_sdf_rect({0, 0, 40, 40}, 3, WHITE);
    draw_sdf_line({2, 2}, {5, 6}, 1, WHITE);
    assert(g_bk.batches.size() == 1 && g_bk.batches[0].count == 2);
    push_scissor({20, 20, 100, 100});
    push_scissor({10, 10, 40, 40});
    draw_sdf_rect({0, 0, 4, 4}, 0, WHITE);
    assert(g_bk.instances.size() == 2);
    draw_sdf_rect({25, 25, 5, 5}, 0, WHITE);
    assert(g_bk.batches.size() == 2 && g_bk.batches[1].clip.width == 30);
    pop_scissor();
    pop_scissor();
    auto font = load_ui_font("Regular.ttf", 20, 0.6f);
    const auto size = measure_ui_text(font, "A\xc3\xa9", 20);
    assert(size.x > 0 && size.y == 20 && font.glyphs.size() == 2);
    draw_ui_text(font, "A\xc3\xa9", {10, 10}, 20, WHITE);
    assert(g_bk.instances.size() == 5 && g_bk.batches.size() == 3);
    assert(g_bk.instances.back().source[2] > 0 && font.glyphs.size() == 2);
    g_bk.icon_path = "Lucide.ttf";
    draw_icon_glyph(to_icon_codepoint(Lucide::gauge), {0, 0}, 16, WHITE);
    assert(g_bk.instances.size() == 6);
    begin_ui_frame();
    assert(g_bk.instances.empty() && g_bk.batches.empty());

    // The four rounded edge strips and solid interior must tile the padded box.
    const Rectangle box{30.5f, 35.25f, 260, 160};
    draw_sdf_rect(box, 18, WHITE, 2, WHITE, 10, {-3, 5}, WHITE);
    assert(g_bk.batches.size() == 1 && g_bk.instances.size() == 5);
    float area = 0;
    for (const auto& item : g_bk.instances) {
        const auto& b = item.bounds;
        area += b[2] * b[3];
        if (item.params[3] == 0) {
            assert(b[0] + item.source[0] == box.x && b[1] + item.source[1] == box.y);
            assert(item.source[2] == box.width && item.source[3] == box.height);
        }
    }
    assert(area == (box.width + 27) * (box.height + 29));
    begin_ui_frame();
    push_scissor({100, 100, 20, 20});
    draw_sdf_rect(box, 18, WHITE);
    assert(g_bk.instances.size() == 1 && g_bk.instances[0].params[3] == 2);
    draw_sdf_rect(box, 18, {255, 255, 255, 200}, 2, WHITE, 10, {}, WHITE);
    assert(g_bk.instances.size() == 2 && g_bk.instances.back().params[3] == 0);
    pop_scissor();
    begin_ui_frame();

    // A wider menu moves only the count, keeping the title at the left inset.
    const auto previous_font = g_ctx.fonts.regular;
    g_ctx.fonts.regular = &font;
    const auto menu = ContextMenu::for_selection(12345);
    const auto& heading = dynamic_cast<const ContextMenuHeading&>(*menu.entries.front());
    assert(heading.trailing && heading.trailing->text() == "12345");
    const float width = heading.measure().width;
    assert(width > heading.value.label.measure().width + heading.trailing->measure().width + 20);
    heading.draw({ 0, 0, width, 32 }, false, 1, 1);
    const auto left = g_bk.instances.front().bounds[0], right = g_bk.instances.back().bounds[0];
    begin_ui_frame();
    heading.draw({ 0, 0, width + 60, 32 }, false, 1, 1);
    assert(g_bk.instances.front().bounds[0] == left && g_bk.instances.back().bounds[0] == right + 60);
    assert(g_bk.instances.front().fill == g_bk.instances.back().fill);
    g_ctx.fonts.regular = previous_font;
    detail::g_bk = {};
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

static void check_quantity_pair(const qui::HorizontalList& row, const char* first, const char* separator, const char* last) {
    using namespace qui;
    assert(row.children.size() == 3);
    const auto& left = dynamic_cast<BoldText&>(*row.children[0]);
    const auto& middle = dynamic_cast<BoldText&>(*row.children[1]);
    const auto& right = dynamic_cast<BoldText&>(*row.children[2]);
    assert(left.content == first && middle.content == separator && right.content == last);
    assert(left.options.bold && middle.options.bold && right.options.bold);
    assert(left.options.profile == Profile::Text && middle.options.profile == Profile::TextDisabled
        && right.options.profile == Profile::Text);
}

static void check_article_footer(const demo::ArticleCard& card, const char* first, const char* separator, const char* last,
    const char* count = nullptr) {
    const auto footer = card.footer();
    if (count) {
        const auto& row = dynamic_cast<qui::SplitRow&>(*footer);
        assert(dynamic_cast<qui::IconedText&>(*row.left).content == count);
        check_quantity_pair(dynamic_cast<qui::HorizontalList&>(*row.right), first, separator, last);
        return;
    }
    const auto& aligned = dynamic_cast<qui::Aligned&>(*footer);
    assert(aligned.options.align == qui::Align::End);
    check_quantity_pair(dynamic_cast<qui::HorizontalList&>(*aligned.child), first, separator, last);
}

static void check_inventory() {
    using namespace demo;
    const Article sample{ "2000000000015", "Desk tray", 100, 200, 300, 450,
        { { "001.001.001", 1, 7 }, { "a01.b23.1C4", 0, 30 } } };
    assert(sample.locations.size() == 2 && sample.stock().total() == 38);
    assert(sample.locations.contains("A01.B23.1C4") && matches_article(sample, "a01.b23.1c4"));
    ArticleLocations locations = sample.locations;
    assert(!locations.add({ "A01.B23.1c4", 1 }) && !locations.add({ "002.002.002", 0 }));
    for (auto bad : { "", "001.001.00", "001.001.0000", "001-001.001", "001.001.0_0", "001..01.001" })
        assert(!locations.add({ bad, 1 }));
    assert(locations == sample.locations);
    assert(locations.add({ "002.002.002", 4294967295u, 4294967295u }));
    assert(locations.stock().free_qty == 4294967296ULL && locations.stock().total() == 8589934628ULL);
    assert(locations.set_free("002.002.002", 0) && locations.size() == 3);
    assert(locations.add({ "003.003.003", 5 }) && locations.set_free("003.003.003", 0));
    assert(!locations.contains("003.003.003") && !locations.set_free("003.003.003", 6));
    assert(sample.volume_dm3() == 6.0);
    assert(sample.to_quoted_row() == R"("2000000000015","Desk tray","100","200","300","6","450","1","37")");
    assert((Article{ "1", "A", 210, 148, 12 }.formatted_volume() == "0.37"));
    assert((Article{ "2", "B", 420, 160, 280 }.formatted_volume() == "18.82"));
    assert((Article{ "3", "C", 100, 120, 100 }.formatted_volume() == "1.2"));
    assert((Article{ "4", "D", 10, 10, 10 }.formatted_volume() == "0"));
    Article rounded_article{ "5", "Notebook", 210, 148, 12 };
    DetailedArticleCard rounded_card(rounded_article);
    const auto rounded_fields = rounded_card.details();
    assert(dynamic_cast<Text&>(*dynamic_cast<SplitRow&>(*rounded_fields.children[4]).right).content == "0.37 dm\xC2\xB3");
    InventoryView view({ sample, { "2000000000022", "Pen", 145, 12, 10, 9.5 } });
    assert(view.refresh().controls(view.masks, 500).get() == &view.masks);
    auto& base = dynamic_cast<ArticleCard&>(*view.cards.grid().children.front());
    auto& article = base.record;
    assert(!base.options.accent_profile);
    base.with_layout([](VerticalList& body) {
        assert(dynamic_cast<Text&>(*body.children.front()).content == "#2000000000015");
    });
    auto fields = base.details();
    assert(fields.children.size() == 1 && dynamic_cast<IconedText&>(*fields.children.front()).content == "Desk tray");
    check_article_footer(base, "1", "+", "37", "2 locations");
    check_article_footer(dynamic_cast<ArticleCard&>(*view.cards.grid().children.back()), "0", "+", "0", "0 locations");
    assert(matches_article(article, "1 + 37") && matches_article(article, "37"));
    assert(matches_article(article, article.number) && matches_article(article, "#2000000000015"));
    view.search.content = "TRAY";
    view.search.update(0, true);
    view.masks.select(1);
    view.refresh();
    assert(view.cards.grid().children.size() == 1 && view.masks.selected_item()->text() == "Detailed");
    auto& detailed = dynamic_cast<DetailedArticleCard&>(*view.cards.grid().children.front());
    assert(&detailed.record == &article);
    check_article_footer(detailed, "1", "+", "37", "2 locations");
    fields = detailed.details();
    assert(fields.children.size() == 6);
    std::size_t row = 1;
    for (auto expected : { "100 mm", "200 mm", "300 mm", "6 dm\xC2\xB3", "450 gr" }) {
        const auto& measurement = dynamic_cast<SplitRow&>(*fields.children[row++]);
        assert(dynamic_cast<Text&>(*measurement.right).content == expected);
    }

    view.handle_menu_action(article, "modify");
    auto& editor = *view.editor;
    auto check_stock = [&](const char* total) {
        const auto form = editor.article_fields();
        assert(form.children.size() == 6);
        const auto& stock = dynamic_cast<HorizontalList&>(*form.children.back());
        assert(stock.children.size() == 3);
        auto column = [&](std::size_t index, Lucide icon, const char* label) {
            const auto& field = dynamic_cast<VerticalList&>(*stock.children[index]);
            assert(field.expands_x() && field.options.align == Align::Stretch && field.children.size() == 2);
            const auto& heading = dynamic_cast<IconedText&>(*field.children[0]);
            assert(heading.icon == to_icon_codepoint(icon) && heading.content == label);
            auto& box = dynamic_cast<UnitBox&>(*field.children[1]);
            assert(box.unit.text() == "pcs" && box.options.disabled);
            return &box;
        };
        assert(column(0, Lucide::boxes, "Free") == &editor.free);
        assert(column(1, Lucide::lock_keyhole, "Allocated")->content == "37");
        assert(column(2, Lucide::sigma, "Total")->content == total);
    };
    assert(!editor.is_dirty() && editor.is_valid() && editor.location_grid.grid().children.size() == 2);
    check_stock("38");
    assert(editor.locations.set_free("001.001.001", 4294967295u));
    editor.refresh_locations();
    check_stock("4294967332");
    assert(editor.locations.set_free("001.001.001", 0));
    editor.refresh_locations();
    assert(editor.is_dirty() && editor.is_valid() && article.stock().free_qty == 1);
    check_stock("37");
    assert(editor.locations.set_free("001.001.001", 1));
    editor.refresh_locations();
    assert(!editor.is_dirty());
    assert(editor.height.unit.text() == "mm" && editor.weight.unit.text() == "gr");
    assert(MeasurementBox("mm", 0.00001).value() == 0.00001);
    editor.name.content = "  ";
    assert(!editor.apply_changes());
    editor.name.content = "Letter holder";
    for (auto invalid : { "", "-1", "0", "1.2,3", "10 mm" }) {
        editor.height.content = invalid;
        assert(!editor.is_valid() && !editor.apply_changes() && article.name == sample.name);
    }
    editor.height.content = "50,5";
    editor.width.content = "100";
    editor.depth.content = "200";
    editor.weight.content = "201.5";
    assert(editor.apply_changes() && !editor.is_dirty());
    assert(article.volume_dm3() == 1.01 && article.weight_g == 201.5 && article.name == "Letter holder");
    assert(article.number == sample.number && article.locations == sample.locations);
    view.invalidate_records();
    view.refresh();
    assert(view.cards.grid().children.empty());
}

static void check_order_articles() {
    using namespace demo;
    InventoryView inventory({ { "A", "Tray" },
        { .number = "B", .name = "Pen", .locations = { { "001.001.001", 300, 40 }, { "001.001.002", 25, 2 } } }, { "C", "Lamp" } });
    inventory.search.content = "Lamp";
    inventory.search.update(0, true);
    inventory.refresh();
    assert(inventory.cards.grid().children.size() == 1);
    OrdersView view({ Order{ .items = { { "B", 3 }, { "A", 1 }, { "B", 2 }, { "D", 4 } } } },
        { .inventory = &inventory });
    auto& order = view.rows.front().record;
    view.handle_menu_action(order, "modify");
    auto check = [&](std::size_t index, const char* number, const char* name, const char* requested, const char* actual) {
        const auto& cards = view.editor->article_grid.grid().children;
        assert(cards.size() == 3);
        const auto& card = dynamic_cast<OrderArticleCard&>(*cards[index]);
        assert(card.record.number == number && card.record.name == name && !card.card_options.context_menu);
        check_article_footer(card, requested, "/", actual);
    };
    check(0, "B", "Pen", "5", "325");
    check(1, "A", "Tray", "1", "0");
    check(2, "D", "Not in inventory", "4", "-");
    assert(!view.editor->is_dirty() && order.items.size() == 4);
    inventory.delete_record(inventory.rows.front().record);
    view.handle_menu_action(order, "modify");
    check(1, "A", "Not in inventory", "1", "-");
    Order empty;
    assert(OrderEditor(empty, &inventory).article_grid.grid().children.empty());
}

static void confirm_order_status(demo::OrdersView& view) {
    assert(view.pending_status && view.confirmation.modal.open && !view.dirty);
    view.confirmation.confirmed = true;
    view.confirmation.modal.close();
    view.render_dialogs({ 0, 0, 640, 480 });
    assert(!view.pending_status && !view.confirmation.modal.open);
}

static void check_orders() {
    using namespace demo;
    using namespace std::chrono;
    const auto received = sys_days{ 2026y/May/12 } + 9h + 17min + 42s;
    const Order first{ "ORD-42", OrderStatus::Inactive, received, std::nullopt,
        { { "2000000000022", 3 }, { "2000000000015", 9 } }, "Via Roma 1", "alex@example.com", "Alex" };
    assert(first.items.size() == 2 && first.total_pieces() == 12 && Order{}.total_pieces() == 0);
    assert(first.to_quoted_row() ==
        R"("ORD-42","Inactive","2026-05-12 09:17","","3 x 2000000000022\n9 x 2000000000015","Via Roma 1","alex@example.com","Alex")");
    for (auto query : { "#ord-42", "INACTIVE", "09:17", "not activated", "2000000000015", "#2000000000022", "roma", "@EXAMPLE", "alex" })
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
    assert(dynamic_cast<BoldText&>(*summary.right).content == "12 pcs");
    auto& order = base.order;
    view.search.content = "inactive";
    view.search.update(0, true);
    view.masks.select(1);
    assert(view.refresh().allocated_count == 0 && view.cards.grid().children.size() == 1);
    auto& detailed = dynamic_cast<DetailedOrderCard&>(*view.cards.grid().children.front());
    const auto details = detailed.details();
    assert(details.children.size() == 5 && &detailed.order == &order);
    assert(dynamic_cast<IconedText&>(*details.children.back()).content == Order::not_activated);
    const auto before = floor<seconds>(system_clock::now());
    view.handle_menu_action(order, "status");
    assert(!order.activated_at && view.refresh().inactive_count == 1);
    confirm_order_status(view);
    assert(view.refresh().inactive_count == 0 && view.cards.grid().children.empty());
    const auto activation = order.activated_at;
    assert(order.status == OrderStatus::Allocated && activation && *activation >= before && *activation <= system_clock::now());
    view.search.clear();
    view.search.update(1, true);
    assert(view.refresh().allocated_count == 2);

    view.handle_menu_action(order, "modify");
    auto& editor = *view.editor;
    assert(!editor.is_dirty() && editor.is_valid() && editor.order_fields().children.size() == 6);
    assert(editor.status.options.disabled && editor.activated_at.options.disabled);
    assert(editor.activated_at.value() == activation);
    editor.status.select(0);
    editor.activated_at.content = "2026-";
    assert(!editor.is_dirty() && editor.is_valid() && !editor.apply_changes());
    editor.recipient_address.content = "Via Dante 7";
    editor.recipient_email.content = "clara@example.com";
    editor.recipient_name.content = "Clara";
    editor.received_at.clear();
    assert(!editor.apply_changes() && order.recipient_name == "Alex" && order.activated_at == activation);
    editor.received_at.set_value(received);
    assert(editor.apply_changes() && !editor.is_dirty());
    assert(order.received_at == received && matches_order(order, order.formatted_activated_at()));
    assert(order.activated_at == activation && order.status == OrderStatus::Allocated);
    assert(order.recipient_name == "Clara" && order.recipient_address == "Via Dante 7");
    assert(order.recipient_email == "clara@example.com" && order.number == first.number);
    assert(order.formatted_items() == first.formatted_items());
    view.editor.reset();
    view.handle_menu_action(order, "status");
    assert(order.activated_at == activation);
    confirm_order_status(view);
    assert(!order.activated_at && order.status == OrderStatus::Inactive);
    assert(view.refresh().inactive_count == 1 && view.refresh().allocated_count == 1);
    view.handle_menu_action(order, "delete");
    assert(view.pending_delete == &order && view.confirmation.message == "Delete order #ORD-42?");
    view.delete_record(order);
    assert(!view.editor && !view.pending_delete && view.refresh().inactive_count == 0);
    assert(view.cards.grid().children.size() == 1);
}

static void check_entity_multi_select() {
    using namespace demo;
    using namespace qui;
    auto check_badge = [](const Badge& badge, const char* expected) {
        assert(badge.label.text() == expected);
        assert(badge.options.profile == Profile::TextDisabled && badge.options.dot);
    };
    assert(ContextMenu::for_selection(0).empty());
    assert(ContextMenu::for_selection(1).empty());
    auto check_menu = [](const ContextMenu& menu, std::initializer_list<const char*> expected) {
        assert(menu.entries.size() == expected.size() + 2);
        const auto& heading = dynamic_cast<const ContextMenuHeading&>(*menu.entries[0]);
        assert(heading.value.label.text() == "Multi selection" && !heading.interactive());
        assert(std::get<Text>(heading.value.label.value).options.profile == Profile::TextDisabled);
        assert(heading.trailing && heading.trailing->text() == "2");
        assert(std::get<Text>(heading.trailing->value).options.profile == Profile::TextDisabled);
        assert(dynamic_cast<const ContextMenuSeparator*>(menu.entries[1].get()));
        std::size_t i = 2;
        for (const char* label : expected) {
            const auto& entry = *menu.entries[i++];
            if (!label) assert(dynamic_cast<const ContextMenuSeparator*>(&entry));
            else {
                const auto& item = dynamic_cast<const ContextMenuItem&>(entry);
                assert(item.value.label.text() == label);
            }
        }
    };

    const std::chrono::sys_seconds previous{ std::chrono::seconds{12345} };
    OrdersView orders({ { "ORD-1", OrderStatus::Inactive, {}, previous },
        { "ORD-2", OrderStatus::Allocated, {}, previous }, { "ORD-3", OrderStatus::Inactive } });
    const auto order_row = orders.refresh().controls(orders.masks, 900, 2);
    const auto& order_list = dynamic_cast<const HorizontalList&>(*order_row);
    assert(order_list.children.size() == 4);
    assert(dynamic_cast<const Badge&>(*order_list.children[1]).label.text() == "2 Inactive");
    assert(dynamic_cast<const Badge&>(*order_list.children[2]).label.text() == "1 Allocated");
    check_badge(dynamic_cast<const Badge&>(*order_list.children[3]), "2 selected");
    assert(orders.cards.grid().options.selectable);
    std::vector<Order*> order_targets = { &orders.rows.front().record, &std::next(orders.rows.begin())->record };
    assert(!order_targets[0]->activated_at && order_targets[1]->activated_at == previous);
    orders.context_menu->show_multi(order_targets);
    check_menu(orders.context_menu->menu, { "Copy", nullptr, "Allocate all", "Deallocate all", nullptr, "Delete" });
    orders.handle_multi_menu_action(order_targets, "status:1");
    assert(!order_targets[0]->activated_at && order_targets[1]->activated_at == previous);
    confirm_order_status(orders);
    assert(orders.refresh().allocated_count == 2 && orders.refresh().inactive_count == 1);
    assert(order_targets[0]->activated_at && order_targets[1]->activated_at == previous);
    orders.context_menu->show_multi(order_targets);
    check_menu(orders.context_menu->menu, { "Copy", nullptr, "Allocate all", "Deallocate all", nullptr, "Delete" });
    orders.handle_multi_menu_action(order_targets, "status:1");
    confirm_order_status(orders);
    assert(!orders.dirty && order_targets[1]->activated_at == previous);
    orders.handle_multi_menu_action(order_targets, "status:0");
    confirm_order_status(orders);
    assert(orders.refresh().inactive_count == 3 && orders.refresh().allocated_count == 0);
    assert(!order_targets[0]->activated_at && !order_targets[1]->activated_at);
    orders.handle_multi_menu_action(order_targets, "status:0");
    confirm_order_status(orders);
    assert(!orders.dirty);
    orders.handle_multi_menu_action(order_targets, "status:1");
    orders.delete_records(order_targets);
    assert(!orders.pending_status && !orders.confirmation.modal.open);
    assert(orders.rows.size() == 1 && orders.rows.front().record.number == "ORD-3");

    InvoicesView invoices({ { "INV-1", "A", 10, InvoiceStatus::Unpaid },
        { "INV-2", "B", 20, InvoiceStatus::Paid }, { "INV-3", "C", 30, InvoiceStatus::Unpaid } });
    const auto invoice_row = invoices.refresh().controls(invoices.masks, 900, 3);
    const auto& invoice_list = dynamic_cast<const HorizontalList&>(*invoice_row);
    assert(invoice_list.children.size() == 4);
    check_badge(dynamic_cast<const Badge&>(*invoice_list.children[3]), "3 selected");
    assert(invoices.cards.grid().options.selectable);
    std::vector<Invoice*> invoice_targets = { &invoices.rows.front().record, &std::next(invoices.rows.begin())->record };
    invoices.context_menu->show_multi(invoice_targets);
    check_menu(invoices.context_menu->menu,
        { "Copy", nullptr, "Mark all as Paid", "Mark all as Unpaid", nullptr, "Delete" });
    invoices.handle_multi_menu_action(invoice_targets, "status:1");
    assert(invoices.refresh().paid_count == 2 && invoices.refresh().unpaid_count == 1);
    invoices.handle_multi_menu_action(invoice_targets, "status:0");
    assert(invoices.refresh().unpaid_count == 3 && invoices.refresh().paid_count == 0);
    invoices.delete_records(invoice_targets);
    assert(invoices.rows.size() == 1 && invoices.rows.front().record.number == "INV-3");

    InventoryView inventory({ { "A1", "Pen" }, { "A2", "Tray" }, { "A3", "Lamp" } });
    assert(inventory.refresh().controls(inventory.masks, 900, 0).get() == &inventory.masks);
    const auto inv_row = inventory.refresh().controls(inventory.masks, 900, 1);
    const auto& inv_list = dynamic_cast<const HorizontalList&>(*inv_row);
    assert(inv_list.children.size() == 2);
    check_badge(dynamic_cast<const Badge&>(*inv_list.children[1]), "1 selected");
    assert(inventory.cards.grid().options.selectable);
    std::vector<Article*> article_targets = { &inventory.rows.front().record, &std::next(inventory.rows.begin())->record };
    inventory.context_menu->show_multi(article_targets);
    check_menu(inventory.context_menu->menu, { "Copy", nullptr, "Delete" });
    inventory.delete_records(article_targets);
    assert(inventory.rows.size() == 1 && inventory.rows.front().record.number == "A3");
}

static void check_empty_grid() {
    using namespace qui;
    using namespace demo;
    const auto prev_fonts = g_ctx.fonts;
    const float prev_scale = g_ctx.dpi_scale;
    g_ctx.dpi_scale = 1.0f;
    detail::g_bk = {};
    detail::g_bk.width = detail::g_bk.fb_width = 640;
    detail::g_bk.height = detail::g_bk.fb_height = 480;
    detail::g_bk.icon_path = "Lucide.ttf";

    detail::UiFont regular{ .pt_size = 12, .pixels = 12 };
    detail::UiFont bold{ .pt_size = 12, .pixels = 12 };
    detail::UiFont title{ .pt_size = 16, .pixels = 16 };
    for (int cp = 32; cp < 127; ++cp) {
        regular.glyphs[cp] = { .advance = 10, .atlas = { 2, 2, 4, 8 } };
        title.glyphs[cp] = { .advance = 12, .atlas = { 3, 3, 4, 8 } };
    }
    for (char ch : std::string_view("Empty")) {
        bold.glyphs[static_cast<unsigned char>(ch)] = { .advance = 6, .atlas = { 1, 1, 4, 8 } };
    }
    g_ctx.fonts.regular = &regular;
    g_ctx.fonts.regular_bold = &bold;
    g_ctx.fonts.title = &title;

    const Rgba disabled{ 120, 130, 140, 255 };
    push_style_color(ColorSlot::TextDisabled, disabled);
    auto collect_empty_glyphs = [&](float min_y = -1.0f) {
        std::vector<detail::Instance> out;
        for (const auto& inst : detail::g_bk.instances) {
            // Header badges can use the same bold glyphs as the grid placeholder.
            if (inst.params[3] == 2.0f && inst.source[0] == 1.0f && inst.bounds[1] > min_y)
                out.push_back(inst);
        }
        return out;
    };
    auto assert_empty_centered = [&](Rectangle area, float min_y = -1.0f) {
        const auto glyphs = collect_empty_glyphs(min_y);
        assert(glyphs.size() == 5);
        const float expected_x = area.x + (area.width - 30.0f) * 0.5f;
        assert(glyphs.front().bounds[0] == expected_x);
        if (min_y < 0.0f) assert(glyphs.front().bounds[1] == area.y + (area.height - 12.0f) * 0.5f);
        assert(glyphs.front().fill[0] == disabled.r / 255.0f &&
            glyphs.front().fill[1] == disabled.g / 255.0f &&
            glyphs.front().fill[2] == disabled.b / 255.0f &&
            glyphs.front().fill[3] == disabled.a / 255.0f);
    };

    const Rectangle area{ 10, 20, 200, 100 };
    Grid grid({ .virtualize_rows = true });
    assert(grid.measure(area.width, area.height).height == 12.0f);
    detail::begin_ui_frame();
    grid.render(area);
    assert_empty_centered(area);

    // Null-only children still count as empty.
    grid.children.emplace_back();
    grid.invalidate_layout();
    detail::begin_ui_frame();
    grid.render(area);
    assert_empty_centered(area);

    // An empty clip on a virtualized grid skips drawing the placeholder.
    detail::begin_ui_frame();
    detail::push_scissor({ 0, 0, 0, 0 });
    grid.render(area);
    detail::pop_scissor();
    assert(collect_empty_glyphs().empty());

    ScrollableGrid scrollable;
    assert(scrollable.grid().measure(area.width, area.height).height == 32.0f);
    detail::begin_ui_frame();
    scrollable.render(area);
    assert_empty_centered(area);
    assert(scrollable.scroll.scroll_y == 0.0f);

    const Rectangle view_area{ 0, 0, 640, 480 };
    auto check_entity_empty = [&](auto& view) {
        detail::begin_ui_frame();
        view.render(view_area);
        assert_empty_centered(view_area, 40.0f);
    };
    OrdersView orders;
    InvoicesView invoices;
    InventoryView inventory;
    check_entity_empty(orders);
    check_entity_empty(invoices);
    check_entity_empty(inventory);

    OrdersView filtered_orders({ { "ORD-1", OrderStatus::Inactive } });
    filtered_orders.search.content = "nope";
    filtered_orders.search.update(0, true);
    check_entity_empty(filtered_orders);

    Order empty_order;
    OrderEditor empty_editor(empty_order);
    OrderEditor::Columns columns(empty_editor);
    assert(columns.items.children.at(1).get() == &empty_editor.article_grid);
    detail::begin_ui_frame();
    empty_editor.article_grid.render(area);
    assert_empty_centered(area);

    pop_style_color();
    g_ctx.fonts = prev_fonts;
    g_ctx.dpi_scale = prev_scale;
    detail::g_bk = {};
}

int main() {
    check_modules(qui::g_ctx);
    check_wrapping();
    check_backend();
    check_empty_grid();
    check_search();
    check_unit_boxes();
    check_date_time_box();
    check_invoices();
    check_order_articles();
    check_orders();
    check_inventory();
    check_entity_multi_select();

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
