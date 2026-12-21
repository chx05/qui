#include "../qui.hpp"
#include "../demo/invoices_view.hpp"

#include <cassert>

void check_modules(qui::UiContext& context);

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

static void check_invoices() {
    using namespace demo;
    const Invoice first{ "INV-21", "Design", 1234.5, InvoiceStatus::Unpaid, "EUR",
        "Giulia Rossi", "12/05/2026 10:30" };
    for (auto query : { "#inv-21", "DESIGN", "1234.50", "EUR1,234.50", "unpaid", "eur",
        "rossi", "12/05/2026", "10:30" })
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
    card.on_click();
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
    detailed.on_click();
    view.masks.select(0);
    assert(view.refresh().paid_count == 1 && view.refresh().paid_total == first.price);
    assert(view.cards.grid().measure(400, 500).height == base_height);
    view.set_invoices({});
    assert(view.refresh().paid_count == 0 && view.cards.grid().children.empty());
}

int main() {
    check_modules(qui::g_ctx);
    check_search();
    check_invoices();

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
