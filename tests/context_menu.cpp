// Keep simulated input separate from the other tests.
#include <qui/backend/scissor.hpp>
#include <qui/backend/shapes.hpp>
#include <qui/widgets/label.hpp>

#include <cassert>
#include <chrono>
#include <format>
#include <string>
#include <type_traits>
#include <vector>

namespace {
    enum class Event { None, Press, Held, Release, Escape, RightPress, RightRelease };
    Event event;
    Vector2 mouse;
    float wheel;
    Rectangle panel, thumb;
    Color panel_color, panel_border;
    Rectangle dot, previous_dot;
    Color dot_color, previous_dot_color;
    int dot_count;
    int clip_depth;
    std::vector<Rectangle> controls, nested_cards, nested_inputs;
    Rectangle grid_thumb;
    const char* paste = nullptr;
    const char* typed = "";
    bool ctrl_held = false;
    bool left_shift_held = false;
    bool right_shift_held = false;
    std::string clipboard;
}

namespace qui::detail {
    inline void skip_draw() {}
    inline void record_rect(Rectangle r, float radius, Color color, float = 0, Color border = {}, float = 0,
        Vector2 = {}, Color = {}, Color = {}) {
        if (clip_depth == 1 && r.width == r.height && r.width == 2 * radius) {
            previous_dot = dot;
            previous_dot_color = dot_color;
            dot = r;
            dot_color = color;
            ++dot_count;
        }
        if (clip_depth == 1 && r.width == g_style.scrollbar_size) grid_thumb = r;
        else if (clip_depth == 1 && r.height > 10) controls.push_back(r);
        if (clip_depth == 2 && r.height > 40) nested_cards.push_back(r);
        else if (clip_depth == 2 && r.height > 10) nested_inputs.push_back(r);
        if (clip_depth) return;
        if (r.width == g_style.scrollbar_size) thumb = r;
        else {
            panel = r;
            panel_color = color;
            panel_border = border;
        }
    }

    // Clip nested views so offscreen grid cards cannot intercept clicks on a modal footer.
    inline void clip(Rectangle bounds) {
        if (++clip_depth > 1) push_scissor(bounds);
    }
    inline void unclip() {
        assert(clip_depth > 0);
        if (clip_depth-- > 1) pop_scissor();
    }
}

#define GetFrameTime() (1.0f / 30.0f)
#define GetScreenWidth() 640
#define GetScreenHeight() 400
#define GetMouseWheelMove() (::wheel)
#define GetMousePosition() (::mouse)
#define IsKeyPressed(key) (((key) == KEY_ESCAPE && event == Event::Escape) || ((key) == KEY_V && ::paste))
#define IsKeyDown(key) (((key) == KEY_LEFT_CONTROL && (::paste || ::ctrl_held)) || ((key) == KEY_LEFT_SHIFT && ::left_shift_held) || ((key) == KEY_RIGHT_SHIFT && ::right_shift_held))
#define GetClipboardText() (::paste)
#define SetClipboardText(value) (::clipboard = (value))
#define GetCharPressed() (*::typed ? *::typed++ : 0)
#define IsMouseButtonPressed(b) ((b) == MOUSE_BUTTON_LEFT ? event == Event::Press : event == Event::RightPress)
#define IsMouseButtonDown(b) (IsMouseButtonPressed(b) || ((b) == MOUSE_BUTTON_LEFT && event == Event::Held))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT ? event == Event::Release : event == Event::RightRelease)
#define draw_sdf_rect record_rect
#define draw_sdf_line(...) skip_draw()
#define push_scissor clip
#define pop_scissor unclip
#include <qui/widgets/tabs_list.hpp>
#include <qui/widgets/combo_box.hpp>
#include "../demo/inventory_view.hpp"
#include "../demo/invoices_view.hpp"
#include "../demo/orders_view.hpp"

using namespace qui;

static void frame(Component& component, Rectangle bounds, Vector2 position, Event input, float delta = 0) {
    begin_frame();
    mouse = position;
    event = input;
    wheel = delta;
    panel = thumb = grid_thumb = {};
    dot_count = 0;
    controls.clear();
    nested_cards.clear();
    nested_inputs.clear();
    component.render(bounds);
    assert(!g_ctx.bypass_popup_block);
    for (auto& draw : g_ctx.deferred_overlays) draw();
    assert(clip_depth == 0);
    end_frame();
}

struct CustomRow : ContextMenuEntry {
    LayoutSize measure() const override { return { 190, 45 }; }
    void draw(Rectangle bounds, bool, float, float) const override {
        assert(bounds.width >= 190 && bounds.height == 45);
    }
    std::optional<ContextMenuSelection> activate() const override {
        return ContextMenuSelection{ IconedText(123, "Reports"), "reports" };
    }
};

struct PassiveRow : CustomRow {
    bool interactive() const override { return false; }
};

static void test_folders() {
    const Rectangle bounds = { 10, 10, 300, 300 };
    ContextMenu tree = {
        ContextMenuFolder("Reports", { ContextMenuFolder("Billing", { CustomRow{} }) }),
        "Other"
    };
    tree.animated = false;
    ContextMenu copy = tree;
    tree.open_at({ 305, 290 });
    auto click = [&](Vector2 p) {
        frame(tree, bounds, p, Event::Press);
        frame(tree, bounds, p, Event::Release);
    };
    frame(tree, bounds, { 200, 240 }, Event::None);
    assert(panel.x == 153 && panel.y == 219 && panel.height == 71);
    click({ 200, 240 });
    assert(panel.height == 102 && tree.is_open() && !tree.take_selection());
    assert(copy.measure(300, 300).height == 71);
    click({ 200, 240 }); // Now over the nested folder.
    // Two indents and one shared 20 px arrow column beyond the widest item.
    assert(panel.width == 274 && panel.x == 36 && panel.height == 150 && panel.y == 140);
    click({ 110, 190 });
    assert(panel.width == 157 && panel.height == 102 && !tree.take_selection());
    click({ 200, 205 });
    assert(panel.height == 71);
    click({ 200, 240 });
    click({ 200, 240 });
    click({ 60, 230 }); // The tree guide is outside the indented item's hit area.
    assert(tree.is_open() && !tree.take_selection());
    click({ 150, 230 });
    auto choice = tree.take_selection();
    assert(choice && choice->key == "reports" && !tree.is_open());

    tree.animated = true;
    tree.open_at({ 10, 10 });
    for (int i = 0; i < 6; ++i) frame(tree, bounds, { 40, 30 }, Event::None);
    assert(panel.height == 71);
    click({ 40, 30 });
    frame(tree, bounds, { 40, 30 }, Event::None);
    assert(panel.height > 71 && panel.height < 102);
    click({ 40, 30 }); // Reverse a partially expanded folder.
    for (int i = 0; i < 6; ++i) frame(tree, bounds, {}, Event::None);
    assert(panel.height == 71 && !tree.take_selection());
    tree.close();
}

static void test_scroll() {
    ContextMenu list = { ContextMenuFolder("More", { "First", "Second", "Third", "Last" }) };
    assert(list.max_height == 0.0f);
    list.animated = false;
    list.max_height = 80;
    const Rectangle bounds = { 0, 0, 400, 200 };
    list.open_at({ 20, 20 });
    auto click = [&](Vector2 point) {
        frame(list, bounds, point, Event::Press);
        frame(list, bounds, point, Event::Release);
    };
    click({ 40, 40 });
    assert(panel.height == 80 && thumb.height > 0);
    const float top = thumb.y;
    click({ 80, 97 }); // Next child continues behind the panel padding.
    assert(list.is_open() && !list.take_selection());
    frame(list, bounds, { 300, 40 }, Event::None, -5);
    assert(thumb.y == top);
    frame(list, bounds, { 80, 40 }, Event::None, -5);
    assert(thumb.y > top);
    const float x = thumb.x + 1;
    frame(list, bounds, { x, thumb.y + 2 }, Event::Press);
    frame(list, bounds, { x, 20 }, Event::Held);
    frame(list, bounds, { x, 20 }, Event::Release);
    assert(thumb.y == top);
    click({ 40, 40 });
    assert(panel.height == 40 && thumb.height == 0);
    click({ 40, 40 });
    frame(list, bounds, { 80, 40 }, Event::None, -5);
    click({ 80, 80 });
    const auto selected = list.take_selection();
    assert(selected && selected->label.text() == "Last");

    list.max_height = 0;
    list.open_at({ 95, 55 });
    frame(list, { 0, 0, 100, 60 }, {}, Event::None);
    assert(panel.x >= 0 && panel.y >= 0 && panel.x + panel.width <= 100.001f && panel.y + panel.height <= 60.001f);
    list.close();
}

static void test_commands() {
    int commands = 0;
    TabsList tabs({
        .initial_tabs = {},
        .context_menu = {
            ContextMenuSeparator{},
            ContextMenuItem("Logout", [&] { ++commands; })
        },
        .on_select = [](const std::string&) { assert(false); }
    });
    auto& menu = tabs.options.context_menu;
    menu.animated = false;
    menu.open_at({ 10, 40 });
    const Rectangle bar = { 0, 0, 320, 32 };
    for (float y : { 49.0f, 65.0f }) {
        frame(tabs, bar, { 30, y }, Event::Press);
        frame(tabs, bar, { 30, y }, Event::Release);
        if (y == 49.0f) assert(commands == 0 && menu.is_open());
    }
    assert(commands == 1 && !menu.is_open() && !menu.take_selection() && tabs.tabs.empty());

    // The same TabsList can select a deeply nested item without knowing its path.
    menu = ContextMenu{ ContextMenuFolder("Reports", { ContextMenuFolder("Billing", { "Monthly" }) }) };
    menu.animated = false;
    tabs.on_select = [](const std::string& title) { assert(title == "Monthly"); };
    menu.open_at({ 10, 40 });
    for (float y : { 60.0f, 91.0f, 122.0f }) {
        frame(tabs, bar, { 90, y }, Event::Press);
        frame(tabs, bar, { 90, y }, Event::Release);
    }
    assert(!menu.is_open() && tabs.tabs.size() == 1 && tabs.active_tab_title() == "Monthly");
}

static void test_invoice_menu() {
    demo::Invoice invoice{ "INV-21" };
    demo::InvoiceMenu actions;
    demo::InvoiceCard card(invoice, { &actions });
    const Rectangle bounds{ 0, 0, 400, 300 };
    auto open = [&] {
        mouse = { 10, 10 };
        card.on_right_click();
        actions.menu.animated = false;
        assert(actions.target == &invoice && actions.menu.is_open());
    };
    auto click_at = [&](float x, float y) {
        frame(actions.menu, bounds, { x, y }, Event::Press);
        frame(actions.menu, bounds, { x, y }, Event::Release);
        return actions.menu.take_selection();
    };
    auto click = [&](float y) { return click_at(30, y); };
    open();
    assert(!click(30) && actions.menu.is_open()); // Expand Copy folder
    auto choice = click_at(60, 61);
    assert(choice && choice->key == "number" && choice->label.text() == "Code");
    open();
    assert(!click(30) && actions.menu.is_open());
    choice = click_at(60, 92);
    assert(choice && choice->key == "customer" && choice->label.text() == "Customer");
    open();
    assert(!click(30) && actions.menu.is_open());
    choice = click_at(60, 123);
    assert(choice && choice->key == "all" && choice->label.text() == "All");
    open();
    assert(!click(50) && actions.menu.is_open()); // Separator
    choice = click(71);
    assert(choice && choice->key == "status" && choice->label.text() == "Mark as Paid");
    invoice.status = demo::InvoiceStatus::Paid;
    open();
    choice = click(71);
    assert(choice && choice->key == "status" && choice->label.text() == "Mark as Unpaid");
    open();
    choice = click(102);
    assert(choice && choice->key == "modify" && choice->label.text() == "Modify");
    open();
    assert(!click(122) && actions.menu.is_open());
    choice = click(143);
    assert(choice && choice->key == "delete" && choice->label.text() == "Delete");
}

static void test_inventory() {
    using namespace demo;
    struct Dialogs : InventoryView {
        using InventoryView::InventoryView;
        void render(Rectangle bounds) override { render_dialogs(bounds); }
    };
    Dialogs view({ { "2000000000022", "Pen", 145, 12, 10, 9.5, { { "001.001.001", 300, 25 } } } });
    auto& card = dynamic_cast<ArticleCard&>(*view.cards.grid().children.front());
    const Rectangle bounds{ 0, 0, 1100, 800 };
    auto open = [&] {
        mouse = { 10, 10 };
        card.on_right_click();
        view.context_menu->menu.animated = false;
    };
    auto choose = [&](float y) {
        auto& menu = view.context_menu->menu;
        frame(menu, bounds, { 65, y }, Event::Press);
        frame(menu, bounds, { 65, y }, Event::Release);
        return menu.take_selection();
    };
    open();
    assert(!choose(30));
    auto action = choose(61);
    assert(action && action->key == "number");
    view.handle_menu_action(card.record, action->key);
    assert(clipboard == "2000000000022");
    view.handle_menu_action(card.record, "free_qty");
    assert(clipboard == "300");
    view.handle_menu_action(card.record, "allocated_qty");
    assert(clipboard == "25");
    open();
    action = choose(71); // Modify directly follows Copy and its separator.
    assert(action && action->key == "modify");
    view.handle_menu_action(card.record, action->key);
    auto settle = [&] { for (int i = 0; i < 10; ++i) frame(view, bounds, {}, Event::None); };
    settle();
    auto click = [&](Rectangle r) {
        const Vector2 p{ r.x + 8, r.y + 8 };
        frame(view, bounds, p, Event::Press);
        frame(view, bounds, p, Event::Release);
    };
    assert(controls.size() == 10 && !view.editor->is_dirty());
    assert(nested_cards.size() == 1 && nested_cards.front().x > controls[1].x + controls[1].width);
    assert(controls[6].x == controls[1].x && controls[6].width > 120);
    for (int i : { 6, 7, 8 }) {
        assert(controls[i].width == controls[6].width && controls[i].y == controls[6].y);
        click(controls[i]);
        assert(!g_ctx.focused_input_id);
    }
    auto edit = [&] {
        click(nested_cards.front());
        settle();
        auto& dialog = *view.editor->location_editor;
        assert(dialog.dialog.modal.open && dialog.code.options.disabled && dialog.code.content == "001.001.001");
        assert(dialog.quantity.value() == 300 && dialog.dialog.next.options.disabled);
    };
    edit();
    auto& dialog = *view.editor->location_editor;
    click(nested_inputs.back());
    auto& quantity = dialog.quantity;
    assert(g_ctx.focused_input_id == quantity.id);
    quantity.sel_anchor = 0;
    quantity.cursor = 3;
    paste = "1.5";
    frame(view, bounds, {}, Event::None);
    assert(quantity.value() == 300);
    paste = "0";
    frame(view, bounds, {}, Event::None);
    paste = nullptr;
    assert(!dialog.dialog.next.options.disabled && quantity.value() == 0);
    click(controls.back());
    settle();
    assert(view.editor->is_dirty() && view.editor->locations.size() == 1);
    assert(view.editor->free.content == "0" && view.editor->allocated.content == "25" && view.editor->total.content == "25");
    assert(card.record.stock().free_qty == 300);
    frame(view, bounds, {}, Event::Escape);
    settle();
    assert(view.editor->discard.modal.open);
    click(controls.back());
    settle();
    settle();
    assert(!view.editor && card.record.stock().free_qty == 300);

    view.handle_menu_action(card.record, "modify");
    settle();
    edit();
    view.editor->location_editor->quantity.clear();
    frame(view, bounds, {}, Event::None);
    assert(view.editor->location_editor->dialog.next.options.disabled);
    view.editor->location_editor->quantity.content = "0";
    frame(view, bounds, {}, Event::None);
    click(controls.back());
    settle();
    view.editor->weight.clear();
    frame(view, bounds, {}, Event::None);
    assert(view.editor->apply.options.disabled);
    view.editor->weight.content = "10,5";
    frame(view, bounds, {}, Event::None);
    assert(!view.editor->apply.options.disabled);
    click(controls.back());
    settle();
    assert(!view.editor && card.record.weight_g == 10.5 && card.record.stock().free_qty == 0
        && card.record.stock().allocated_qty == 25);

    for (int i = 1; i <= 20; ++i)
        assert(card.record.locations.add({ std::format("A01.001.{:03}", i), 2 }));
    view.handle_menu_action(card.record, "modify");
    view.editor->modal.opacity = 1.0f;
    settle();
    auto& editor = *view.editor;
    assert(editor.location_grid.grid().children.size() == 21 && grid_thumb.height > 0);
    assert(nested_cards[0].y == nested_cards[1].y && nested_cards[0].x < nested_cards[1].x);
    const auto first = nested_cards.front();
    const auto add = controls.front();
    frame(view, bounds, { first.x + 8, first.y + 8 }, Event::None, -1);
    assert(editor.location_grid.scroll.scroll_y > 0 && editor.modal.scroll.scroll_y == 0);
    assert(controls.front().y == add.y && nested_cards.front().y < first.y);
    const Rectangle narrow{ 0, 0, 420, 400 };
    frame(view, narrow, {}, Event::None);
    assert(nested_cards.empty());
    editor.compact.active_tab_id = editor.compact.tabs.back().tab_id;
    frame(view, narrow, {}, Event::None);
    assert(grid_thumb.height > 0 && nested_cards[0].y < nested_cards[1].y);
    editor.location_grid.scroll.scroll_y = 0;
    settle();
    click(nested_cards[1]);
    settle();
    assert(editor.location_editor->code.content == "A01.001.001");
    editor.location_editor->quantity.content = "0";
    frame(view, bounds, {}, Event::None);
    click(controls.back());
    settle();
    assert(editor.locations.size() == 20 && !editor.locations.contains("A01.001.001"));
    assert(editor.free.content == "38" && editor.total.content == "63" && card.record.stock().free_qty == 40);
    click(controls.back());
    settle();
    assert(!view.editor && card.record.stock().total() == 63 && card.record.locations.size() == 20);
}

static void test_new_article() {
    using namespace demo;
    struct Dialogs : InventoryView {
        using InventoryView::InventoryView;
        void render(Rectangle bounds) override {
            if (!editor) header_controls(bounds.width)->render({ 0, 0, bounds.width, 40 });
            render_dialogs(bounds);
        }
    };
    Dialogs view({ { "2000000000015", "Pen", 1, 2, 3, 4 } });
    view.search.content = "New article";
    view.search.update(0, true);
    view.refresh();
    assert(view.cards.grid().children.empty());
    auto step = [&](Vector2 p = {}, Event e = Event::None) {
        frame(view, { 0, 0, 1100, 800 }, p, e);
    };
    auto settle = [&] { for (int i = 0; i < 12; ++i) step(); };
    auto click = [&](Rectangle r) {
        Vector2 p{ r.x + 8, r.y + 8 };
        step(p, Event::Press);
        step(p, Event::Release);
    };
    auto open = [&] {
        settle();
        assert(panel.x > view.masks.measure(640, 40).width && view.new_article.options.profile == Profile::Primary);
        click(panel);
        settle();
        assert(view.editor && controls.size() == 12);
        const auto& editor = *view.editor;
        assert(editor.draft && !editor.is_dirty() && editor.is_valid());
        assert(editor.apply.label.text() == "Import" && !editor.apply.options.disabled);
        assert(editor.cancel.options.profile == Profile::Neutral && controls[10].x == controls[1].x);
        assert(editor.name.content == "New article" && editor.total.content == "0" && editor.locations.empty());
        assert(editor.height.value() == 1 && editor.width.value() == 1
            && editor.depth.value() == 1 && editor.weight.value() == 1);
    };
    open();
    assert(view.editor->code.content == "2000000000022"); // The first code is filtered out.
    const auto cancel = controls[10], submit = controls[11];
    click(cancel);
    settle();
    assert(!view.editor && view.rows.size() == 1);

    open();
    auto& editor = *view.editor;
    click(controls[1]);
    editor.code.sel_anchor = 0;
    editor.code.cursor = 13;
    for (auto invalid : { "123x", "12345678901234", "123\n456" }) {
        paste = invalid;
        step();
        assert(!editor.is_dirty());
    }
    paste = "4006381333932"; // Incorrect check digit.
    step();
    paste = nullptr;
    assert(editor.apply.options.disabled && !editor.code.show_error_border());
    click(submit);
    assert(editor.code.show_error_border() && !editor.modal.closing && view.rows.size() == 1);
    editor.code.content = "2000000000015";
    assert(!editor.is_valid());
    editor.code.content = "4006381333931";
    assert(editor.is_valid() && !editor.code.show_error_border());
    click(controls[2]);
    editor.name.content = "  ";
    click(controls[3]);
    assert(editor.name.show_error_border() && editor.apply.options.disabled);
    editor.name.content = "New article";
    click(controls[0]); // Add a location.
    settle();
    auto& location = *editor.location_editor;
    assert(location.dialog.modal.open && !location.code.options.disabled);
    click(nested_inputs.front());
    for (auto bad : { "123.00!.A0B", "123.001.a0b4", "123.001.\na0b" }) {
        paste = bad;
        step();
        assert(location.code.content.empty() && !location.valid(editor.locations));
    }
    paste = "123.001.a0b";
    step();
    paste = nullptr;
    assert(location.valid(editor.locations));
    for (auto bad : { "", "-1", "1.5", "4294967296", "0" }) {
        location.quantity.content = bad;
        assert(!location.valid(editor.locations));
    }
    location.quantity.content = "12";
    step();
    click(controls.back());
    settle();
    assert(editor.locations.contains("123.001.A0B") && editor.free.content == "12" && nested_cards.size() == 1);
    click(controls[0]);
    settle();
    location.code.content = "123.001.A0b";
    step();
    assert(location.dialog.next.options.disabled);
    step({}, Event::Escape);
    settle();
    assert(!location.dialog.modal.open && !editor.discard.modal.open);
    step({}, Event::Escape);
    settle();
    assert(editor.discard.modal.open);
    click(controls[12]); // Keep editing
    settle();
    assert(!editor.discard.modal.open && editor.locations.size() == 1);
    click(cancel);
    settle();
    assert(editor.discard.modal.open);
    click(controls.back()); // Discard
    settle();
    settle();
    assert(!view.editor && view.rows.size() == 1);

    open();
    click(submit); // Valid defaults can be imported unchanged.
    settle();
    view.refresh();
    assert(!view.editor && view.rows.size() == 2 && view.cards.grid().children.size() == 1);
    assert(view.rows.back().record.number == "2000000000022");
    open();
    assert(view.editor->code.content == "2000000000039");
    view.editor->code.content = "0123456789012";
    click(controls[0]);
    settle();
    view.editor->location_editor->code.content = "b02.123.01x";
    view.editor->location_editor->quantity.content = "23";
    step();
    click(controls.back());
    settle();
    view.editor->weight.content = "2,5";
    click(submit);
    settle();
    const auto& added = view.rows.back().record;
    assert(view.rows.size() == 3 && added.number == "0123456789012" && added.weight_g == 2.5);
    assert(added.locations.size() == 1 && added.locations.contains("B02.123.01X"));
    assert(added.stock().free_qty == 23 && added.stock().allocated_qty == 0);
}

static void test_order_article_border() {
    using namespace demo;
    OrderArticle line{ { .number = "A", .locations = { { "001.001.001", 5, 20 } } }, 6, true };
    OrderArticleCard card(line);
    push_style_color(ColorSlot::Error, { 229, 33, 38 });
    auto error_border = [&](Vector2 point) {
        frame(card, { 10, 10, 280, 160 }, point, Event::None);
        const auto color = card.draw_border;
        return color.r == 229 && color.g == 33 && color.b == 38;
    };
    assert(error_border({}) && error_border({ 20, 20 }));
    line.requested = 5;
    assert(!error_border({ 20, 20 }));
    line.requested = 4;
    assert(!error_border({}));
    assert(line.article.locations.set_free("001.001.001", 0));
    assert(error_border({}));
    line.in_inventory = false;
    assert(error_border({}) && error_border({ 20, 20 }));
    pop_style_color();
}

static void test_grid_selection() {
    using namespace demo;
    int clicks = 0, right_clicks = 0;
    Card first(Spacer(60, 60), { .on_click = [&] { ++clicks; } });
    OrderArticle line{ { .number = "B", .locations = { { "001.001.001", 1 } } }, 2, true };
    Grid grid({ .columns = 2, .virtualize_rows = true }, first, OrderArticleCard(line));
    auto& second = dynamic_cast<Card&>(*grid.children.back());
    first.on_right_click_cb = [&] {
        assert(!grid.selected_count() || grid.is_selected(first));
        ++right_clicks;
    };
    const Rectangle bounds{ 0, 0, 320, 180 };
    auto click = [&](Vector2 p, bool ctrl = false) {
        ctrl_held = ctrl;
        frame(grid, bounds, p, Event::Press);
        frame(grid, bounds, p, Event::Release);
        ctrl_held = false;
    };
    const Vector2 a{ 10, 10 }, b{ 200, 10 };
    frame(grid, bounds, {}, Event::None);
    click(a);
    assert(clicks == 1 && !grid.selected_count());
    grid.options.selectable = true;
    push_style_color(ColorSlot::Text, { 10, 20, 30 });
    push_style_color(ColorSlot::Error, { 229, 33, 38 });
    click(b);
    frame(grid, bounds, b, Event::None);
    assert(grid.is_selected(second) && second.draw_border.r == 10 && second.draw_border.b == 30);
    frame(grid, bounds, a, Event::RightPress);
    frame(grid, bounds, a, Event::RightRelease);
    assert(right_clicks == 1 && !grid.selected_count());
    assert(grid.take_context_cards() == std::vector<Card*>{ &first });
    assert(grid.take_context_cards().empty());
    click(b);
    // Plain left click resets the selection to the clicked card.
    click(a);
    assert(clicks == 2 && grid.selected_count() == 1 && grid.is_selected(first) && !first.selection);
    // Plain left click on the already-selected card deselects it.
    click(a);
    assert(clicks == 3 && !grid.selected_count() && !grid.is_selected(first));
    click(a);
    assert(clicks == 4 && grid.selected_count() == 1 && grid.is_selected(first));
    // Ctrl+click extends the multi-selection.
    click(b, true);
    assert(grid.selected_count() == 2 && (grid.selected_cards() == std::vector<Card*>{ &first, &second }));
    frame(grid, bounds, a, Event::RightPress);
    frame(grid, bounds, a, Event::RightRelease);
    assert(right_clicks == 2 && grid.take_context_cards() == grid.selected_cards());
    assert(grid.take_context_cards().empty());
    frame(grid, bounds, a, Event::Press);
    frame(grid, bounds, b, Event::Release);
    assert(grid.selected_count() == 2);
    const Vector2 gap{ 160, 10 };
    frame(grid, bounds, a, Event::Press);
    frame(grid, bounds, gap, Event::Release);
    frame(grid, bounds, gap, Event::Press);
    frame(grid, bounds, b, Event::Release);
    frame(grid, bounds, gap, Event::RightPress);
    frame(grid, bounds, gap, Event::RightRelease);
    click({ 330, 10 });
    g_ctx.popup_active_this_frame = true;
    click(gap);
    assert(grid.selected_count() == 2);
    click(gap);
    assert(!grid.selected_count() && clicks == 4);
    click(a);
    click(b, true);
    assert(grid.selected_count() == 2);
    // Plain click keeps only the clicked card, even when it was already selected.
    click(b);
    frame(grid, bounds, b, Event::None);
    assert(grid.selected_count() == 1 && grid.is_selected(second) && second.draw_border.r == 10);
    // Ctrl+click still toggles in multi-selection.
    click(a, true);
    assert(grid.selected_count() == 2);
    click(b, true);
    frame(grid, bounds, b, Event::None);
    assert(grid.selected_count() == 1 && !grid.is_selected(second) && second.draw_border.r == 229);
    grid.options.columns = 1;
    grid.options.overscan = 0;
    const float y = first.measure(bounds.width, bounds.height).height + grid.options.gap_y;
    detail::g_bk.scissor_stack.push_back({ 0, y, bounds.width, 40 });
    click({ 10, y - 5 }); // Row gap outside the visible viewport.
    assert(grid.is_selected(first));
    click({ 10, y + 10 }, true);
    assert((grid.selected_cards() == std::vector<Card*>{ &first, &second }));
    detail::g_bk.scissor_stack.pop_back();
    grid.erase_if([&](const Child& child) { return child.get() == &first; });
    assert(grid.selected_count() == 1 && grid.is_selected(second));
    grid.clear();
    assert(!grid.selected_count());

    ScrollableGrid list({ .columns = 1, .virtualize_rows = true, .selectable = true });
    list.add(first);
    list.add(Card(Spacer(60, 240)));
    frame(list, bounds, { 25, 25 }, Event::Press);
    frame(list, bounds, { 25, 25 }, Event::Release);
    assert(list.grid().is_selected(first) && thumb.height > 0);
    const Vector2 bar{ thumb.x + 1, thumb.y + 2 };
    frame(list, bounds, bar, Event::Press);
    frame(list, bounds, { bar.x, bar.y + 70 }, Event::Held);
    frame(list, bounds, { bar.x, bar.y + 70 }, Event::Release);
    assert(list.scroll.scroll_y > 0 && list.grid().is_selected(first));
    frame(list, bounds, { 5, 50 }, Event::Press);
    frame(list, bounds, { 5, 50 }, Event::Release);
    assert(!list.grid().selected_count());
    pop_style_color();
    pop_style_color();
}

static void test_grid_shift_box_selection() {
    using namespace demo;
    int clicks = 0, right_clicks = 0;
    Card first(Spacer(60, 60), { .on_click = [&] { ++clicks; }, .on_right_click = [&] { ++right_clicks; } });
    Card second(Spacer(60, 60), { .on_click = [&] { ++clicks; }, .on_right_click = [&] { ++right_clicks; } });
    Card third(Spacer(60, 60), { .on_click = [&] { ++clicks; }, .on_right_click = [&] { ++right_clicks; } });
    Grid grid({ .columns = 2, .gap_x = 16.0f, .gap_y = 16.0f, .virtualize_rows = true, .selectable = false },
        first, second, third);
    const Rectangle bounds{ 0, 0, 320, 240 };
    const Vector2 a{ 20, 20 }, b{ 200, 20 }, c{ 20, 140 }, gap{ 160, 20 };

    // Non-selectable grids ignore Shift box selection and leave child events active.
    left_shift_held = true;
    frame(grid, bounds, a, Event::None);
    assert(first.is_hovered && !grid.box_selecting);
    frame(grid, bounds, a, Event::Press);
    frame(grid, bounds, b, Event::Held);
    assert(!grid.box_selecting);
    frame(grid, bounds, a, Event::Release);
    assert(clicks == 1 && !grid.selected_count());
    left_shift_held = false;

    grid.options.selectable = true;
    push_style_color(ColorSlot::TextDisabled, { 219, 211, 216 });
    push_style_color(ColorSlot::Text, { 10, 20, 30 });

    // Pre-select first card normally.
    frame(grid, bounds, a, Event::Press);
    frame(grid, bounds, a, Event::Release);
    assert(clicks == 2 && grid.selected_count() == 1 && grid.is_selected(first));
    frame(grid, bounds, b, Event::None);
    assert(second.is_hovered && second.hover_anim > 0.0f);
    const float anim_before_shift = second.hover_anim;

    // Holding Shift blocks hover, left click, and right click on grid children.
    left_shift_held = true;
    frame(grid, bounds, b, Event::None);
    assert(!second.is_hovered && second.hover_anim < anim_before_shift);
    assert(g_ctx.requested_cursor == MOUSE_CURSOR_DEFAULT);
    frame(grid, bounds, b, Event::RightPress);
    frame(grid, bounds, b, Event::RightRelease);
    assert(right_clicks == 0 && grid.take_context_cards().empty());

    // Shift+click without dragging toggles the touched card without firing on_click or clearing others.
    frame(grid, bounds, b, Event::Press);
    assert(grid.box_selecting && grid.is_selected(first) && grid.is_selected(second));
    frame(grid, bounds, b, Event::Release);
    assert(!grid.box_selecting && clicks == 2 && grid.selected_count() == 2);
    assert(grid.is_selected(first) && grid.is_selected(second));

    // Shift+click on empty space preserves selection.
    frame(grid, bounds, gap, Event::Press);
    frame(grid, bounds, gap, Event::Release);
    assert(grid.selected_count() == 2);

    // Shift+drag toggles each touched card (first: on->off, second: on->off, third: off->on)
    // and draws the box in TextDisabled with badge fill/border alphas.
    frame(grid, bounds, a, Event::Press);
    frame(grid, bounds, { 180, 130 }, Event::Held);
    assert(grid.box_selecting && !grid.is_selected(first) && !grid.is_selected(second) && grid.is_selected(third));
    assert(panel.x == 20 && panel.y == 20 && panel.width == 160 && panel.height == 110);
    const Color expected_fill = Rgba(219, 211, 216).with_alpha(0.16f).to_color();
    const Color expected_border = Rgba(219, 211, 216).with_alpha(0.42f).to_color();
    assert(panel_color.r == expected_fill.r && panel_color.g == expected_fill.g &&
        panel_color.b == expected_fill.b && panel_color.a == expected_fill.a);
    assert(panel_border.r == expected_border.r && panel_border.g == expected_border.g &&
        panel_border.b == expected_border.b && panel_border.a == expected_border.a);
    // Moving back off second and third restores their pre-drag state before release.
    frame(grid, bounds, { 100, 40 }, Event::Held);
    assert(!grid.is_selected(first) && grid.is_selected(second) && !grid.is_selected(third));
    // Releasing Shift mid-drag keeps box selection active and child events blocked until LMB release.
    left_shift_held = false;
    frame(grid, bounds, { 180, 130 }, Event::Held);
    assert(grid.box_selecting && !first.is_hovered && !second.is_hovered && !third.is_hovered);
    assert(!grid.is_selected(first) && !grid.is_selected(second) && grid.is_selected(third));
    frame(grid, bounds, { 180, 130 }, Event::Release);
    assert(!grid.box_selecting && panel_color.a != expected_fill.a && clicks == 2);
    assert(panel.width == 152 && panel.height == 96);
    assert((grid.selected_cards() == std::vector<Card*>{ &third }));

    // Right Shift works identically, including horizontal 1D drags.
    right_shift_held = true;
    frame(grid, bounds, a, Event::Press);
    frame(grid, bounds, b, Event::Held);
    assert(grid.box_selecting && grid.is_selected(first) && grid.is_selected(second) && grid.is_selected(third));
    assert(panel.x == 20 && panel.y == 20 && panel.width == 180 && panel.height == 1);
    frame(grid, bounds, b, Event::Release);
    assert(!grid.box_selecting && grid.selected_count() == 3);
    right_shift_held = false;

    // Pressing Shift mid-click (after plain LMB/RMB press) cancels card click delivery.
    frame(grid, bounds, a, Event::Press);
    left_shift_held = true;
    frame(grid, bounds, a, Event::Release);
    assert(clicks == 2 && grid.selected_count() == 3);
    left_shift_held = false;
    frame(grid, bounds, a, Event::RightPress);
    left_shift_held = true;
    frame(grid, bounds, a, Event::RightRelease);
    assert(right_clicks == 0 && grid.take_context_cards().empty());

    // Opening a popup mid-drag cancels the box and restores the pre-drag selection.
    frame(grid, bounds, a, Event::Press);
    frame(grid, bounds, { 180, 130 }, Event::Held);
    assert(!grid.is_selected(first) && !grid.is_selected(second) && !grid.is_selected(third));
    g_ctx.popup_active_this_frame = true;
    frame(grid, bounds, { 180, 130 }, Event::Held);
    assert(!grid.box_selecting && grid.selected_count() == 3);
    frame(grid, bounds, { 180, 130 }, Event::Release);
    left_shift_held = false;

    // Erasing a card during a drag removes it from both selection and base snapshot.
    left_shift_held = true;
    frame(grid, bounds, a, Event::Press);
    grid.erase_if([&](const Child& child) { return child.get() == &third; });
    frame(grid, bounds, { 200, 130 }, Event::Held);
    frame(grid, bounds, { 200, 130 }, Event::Release);
    assert(!grid.selected_count());
    left_shift_held = false;

    // ScrollableGrid: dragging the scrollbar thumb with Shift does not start box selection;
    // wheel-scrolling mid-drag keeps the anchor in grid-local coordinates and selects offscreen cards.
    ScrollableGrid list({ .columns = 1, .virtualize_rows = true, .selectable = true });
    Card s1(Spacer(60, 120));
    Card s2(Spacer(60, 120));
    Card s3(Spacer(60, 120));
    list.add(s1);
    list.add(s2);
    list.add(s3);
    const Rectangle list_bounds{ 0, 0, 260, 200 };
    frame(list, list_bounds, {}, Event::None);
    assert(thumb.height > 0);
    left_shift_held = true;
    const Vector2 bar{ thumb.x + 1, thumb.y + 2 };
    frame(list, list_bounds, bar, Event::Press);
    frame(list, list_bounds, { bar.x, bar.y + 60 }, Event::Held);
    assert(!list.grid().box_selecting && list.scroll.scroll_y > 0);
    frame(list, list_bounds, { bar.x, bar.y + 60 }, Event::Release);
    list.scroll.scroll_y = 0;
    frame(list, list_bounds, { 40, 40 }, Event::Press);
    frame(list, list_bounds, { 40, 180 }, Event::Held, -10.0f);
    assert(list.scroll.scroll_y > 0 && list.grid().box_selecting);
    frame(list, list_bounds, { 40, 180 }, Event::Release);
    assert(list.grid().is_selected(s1) && list.grid().is_selected(s2) && list.grid().is_selected(s3));
    // Verify clamping to viewport prevents touching unseen cards below scissor when not scrolled.
    list.grid().clear_selection();
    list.scroll.scroll_y = 0;
    detail::g_bk.scissor_stack.push_back(list_bounds);
    frame(list, list_bounds, { 40, 40 }, Event::Press);
    frame(list, list_bounds, { 40, 450 }, Event::Held);
    frame(list, list_bounds, { 40, 450 }, Event::Release);
    detail::g_bk.scissor_stack.pop_back();
    assert(list.grid().is_selected(s1) && list.grid().is_selected(s2) && !list.grid().is_selected(s3));
    left_shift_held = false;

    pop_style_color(2);
}

struct OrderDialogs : demo::OrdersView {
    using demo::OrdersView::OrdersView;
    void render(Rectangle bounds) override {
        g_ctx.overlay_bounds = bounds;
        render_dialogs(bounds);
    }
};

static void test_new_order() {
    using namespace demo;
    using namespace std::chrono;
    InventoryView inventory({ { "A", "Tray", 1, 2, 3, 4, { { "00A.001.001", 9 } } } });
    OrderDialogs view({ { "ORD-1000" } }, { .inventory = &inventory });
    view.search.content = "Alex";
    view.search.update(0, true);
    view.refresh();
    assert(view.cards.grid().children.empty());

    const Rectangle bounds{ 0, 0, 1100, 760 };
    auto settle = [&] { for (int i = 0; i < 12; ++i) frame(view, bounds, {}, Event::None); };
    auto click = [&](Rectangle r) {
        const Vector2 p{ r.x + 8, r.y + 8 };
        frame(view, bounds, p, Event::Press);
        frame(view, bounds, p, Event::Release);
    };
    settle();
    auto header = view.header_controls(bounds.width);
    const Vector2 button{ view.masks.measure(bounds.width, 40).width + 16, 20 };
    const auto before = floor<seconds>(system_clock::now());
    frame(*header, { 0, 0, bounds.width, 40 }, button, Event::Press);
    frame(*header, { 0, 0, bounds.width, 40 }, button, Event::Release);
    settle();
    assert(view.new_order.options.profile == Profile::Primary && view.editor && view.editor->draft);
    auto& editor = *view.editor;
    assert(editor.code.content == "ORD-1001" && !editor.is_dirty() && editor.is_valid());
    assert(editor.received_at.value() >= before && editor.received_at.value() <= floor<seconds>(system_clock::now()));
    assert(editor.recipient_address.content.empty() && editor.recipient_email.content.empty()
        && editor.recipient_name.content.empty());
    assert(editor.articles.empty() && nested_cards.empty() && editor.article_grid.grid().children.empty());
    assert(controls.size() == 8 && controls[5].x > controls[0].x + controls[0].width);
    assert(editor.apply.label.text() == "Create" && !editor.apply.options.disabled);

    const Rectangle compact{ 0, 0, 420, 400 };
    frame(view, compact, {}, Event::None);
    assert(controls.size() == 4); // Code, received at and the footer.
    auto& tabs = editor.compact_stacked;
    tabs.active_tab_id = tabs.tabs[1].tab_id;
    frame(view, compact, {}, Event::None);
    assert(controls.size() == 5); // All three recipient fields.
    tabs.active_tab_id = tabs.tabs[2].tab_id;
    frame(view, compact, {}, Event::None);
    assert(controls.size() == 3); // Add and the footer.
    settle();

    click(controls.front());
    assert(g_ctx.focused_input_id == editor.code.id);
    for (auto invalid : { "", "  ", "ORD-1000", "#ORD-1000" }) {
        editor.code.content = invalid;
        assert(!editor.is_valid() && !editor.apply_changes());
    }
    click(controls.back());
    assert(editor.code.show_error_border() && editor.apply.options.disabled && view.rows.size() == 1);
    editor.code.content = "CUSTOM-1";
    editor.received_at.content.clear();
    assert(!editor.is_valid());
    const auto received = sys_days{ 2026y/May/1 } + 12h + 30min;
    editor.received_at.set_value(received);
    editor.recipient_address.content = "Via Roma 1";
    editor.recipient_email.content = "alex@example.com";
    editor.recipient_name.content = "Alex";
    click(controls[5]);
    settle();
    assert(editor.picker && nested_cards.size() == 1);
    click(nested_cards.front());
    click(controls.back());
    settle();
    editor.picker->selected.front()->content = "3";
    click(controls.back());
    settle();
    assert(!editor.picker && nested_cards.size() == 1 && nested_cards.front().x > controls[0].x + controls[0].width);
    assert(view.rows.size() == 1 && editor.order.items.empty());
    click(controls.back());
    settle();
    assert(!view.editor && view.rows.size() == 2 && view.refresh().inactive_count == 1);
    const auto& order = view.rows.back().record;
    assert(order.number == "CUSTOM-1" && order.received_at == received && !order.activated_at);
    assert(order.recipient_address == "Via Roma 1" && order.recipient_email == "alex@example.com"
        && order.recipient_name == "Alex");
    assert(order.formatted_items() == "3 x A" && inventory.rows.front().record.stock().free_qty == 9);

    view.open_new();
    settle();
    assert(view.editor->code.content == "ORD-1002" && view.editor->articles.empty());
    view.editor->code.content = "Discard me";
    frame(view, bounds, {}, Event::Escape);
    settle();
    assert(view.editor->discard.modal.open);
    click(controls.back());
    settle();
    settle();
    assert(!view.editor && view.rows.size() == 2);
}

static void test_order_article_actions() {
    using namespace demo;
    InventoryView inventory({ { "A", "Tray", 10, 20, 30, 40, { { "00A.001.001", 4 } } },
        { "B", "Pen", 1, 2, 3, 4, { { "00B.001.001", 9 } } } });
    OrderDialogs view({ Order{ .items = { { "B", 3 }, { "A", 1 }, { "B", 2 }, { "D", 4 } } } },
        { .inventory = &inventory });
    auto& order = view.rows.front().record;
    const Rectangle bounds{ 0, 0, 1100, 760 };
    auto settle = [&] { for (int i = 0; i < 12; ++i) frame(view, bounds, {}, Event::None); };
    auto click = [&](Rectangle r, bool right = false, bool ctrl = false) {
        const Vector2 p{ r.x + 10, r.y + 10 };
        ctrl_held = ctrl;
        frame(view, bounds, p, right ? Event::RightPress : Event::Press);
        frame(view, bounds, p, right ? Event::RightRelease : Event::Release);
        ctrl_held = false;
    };
    auto open = [&](int index) {
        click(nested_cards[index], true);
        assert(view.editor->article_menu.is_open());
        settle();
        return panel;
    };
    auto choose = [&](Rectangle menu, float offset) {
        menu.y += offset;
        click(menu);
        settle();
    };
    view.handle_menu_action(order, "modify");
    settle();
    auto& editor = *view.editor;
    auto& grid = editor.article_grid.grid();
    auto check_counter = [&](const char* expected) {
        OrderEditor::Columns columns(editor);
        const auto& heading = dynamic_cast<const OrderEditor::Columns::ArticlesHeading&>(*columns.items.children.front());
        assert(heading.title.content == "Articles");
        if (expected) {
            assert(heading.badge && heading.badge->label.text() == expected);
            assert(heading.badge->options.profile == Profile::TextDisabled && heading.badge->options.dot);
        }
        else assert(!heading.badge);
    };
    assert(view.cards.grid().options.selectable && grid.options.selectable && nested_cards.size() == 3);
    check_counter(nullptr);
    assert(dot_count == 0);
    auto single = open(0);
    choose(single, 10);
    assert(clipboard == "5 x B" && !grid.selected_count());
    choose(open(0), 72); // Modify quantity goes straight to the aggregated amount.
    assert(editor.picker && editor.picker->editing && editor.picker->selected.size() == 1);
    assert(editor.picker->selected.front()->value() == 5 && editor.picker->dialog.next.options.disabled);
    assert(editor.picker->dialog.back.label.text() == "Cancel" && editor.picker->dialog.next.label.text() == "Apply");
    assert(!dot_count && panel.width == 440);
    editor.picker->selected.front()->content = "6";
    frame(view, bounds, {}, Event::Escape);
    settle();
    assert(!editor.picker && !editor.is_dirty() && editor.articles.at("B").requested == 5);
    const float first_card_y = nested_cards.front().y;
    click(nested_cards[1]);
    frame(view, bounds, {}, Event::None);
    assert(dot_count == 1);
    assert(nested_cards.front().y - first_card_y < 0.01f && first_card_y - nested_cards.front().y < 0.01f);
    check_counter("1 selected");
    choose(open(0), 10);
    assert(clipboard == "5 x B" && !grid.selected_count());
    click(nested_cards[1]);
    click(nested_cards[0], false, true);
    check_counter("2 selected");
    choose(open(2), 10);
    assert(clipboard == "4 x D" && !grid.selected_count());
    click(nested_cards[1]);
    click(nested_cards[0], false, true);
    assert(grid.selected_count() == 2 && !editor.is_dirty());
    auto multi = open(0);
    assert(multi.height == single.height + 10); // Header and divider replace Modify.
    choose(multi, 10); // Passive heading.
    assert(editor.article_menu.is_open());
    choose(multi, 51);
    assert(clipboard == "B,A" && grid.selected_count() == 2);
    choose(open(1), 82); // Quantity inputs are in grid order, regardless of which card was clicked.
    assert(editor.picker && editor.picker->selected.size() == 2);
    auto& inputs = editor.picker->selected;
    assert(inputs[0]->article.number == "B" && inputs[0]->value() == 5);
    assert(inputs[1]->article.number == "A" && inputs[1]->value() == 1);
    inputs[0]->content = "10";
    inputs[1]->content = "4";
    click(controls.back());
    assert(editor.picker->dialog.next.options.disabled && !editor.is_dirty());
    inputs[0]->content = "7";
    click(controls.back());
    settle();
    assert(!editor.picker && editor.is_dirty() && grid.selected_count() == 2);
    assert(editor.articles.at("B").requested == 7 && editor.articles.at("A").requested == 4);
    assert(order.formatted_items() == "3 x B\n1 x A\n2 x B\n4 x D");
    choose(open(0), 82);
    assert(editor.picker->selected.front()->value() == 7);
    editor.picker->selected.front()->content = "5";
    editor.picker->selected.back()->content = "1";
    click(controls.back());
    settle();
    assert(!editor.is_dirty());
    click(nested_cards[2]); // Plain click on an unselected card resets selection to that card.
    assert(grid.selected_count() == 1 && grid.is_selected(static_cast<Card&>(*grid.children[2])));
    click(nested_cards[2]); // Plain click on the sole selected card deselects it.
    assert(!grid.selected_count());
    check_counter(nullptr);
    click(nested_cards[0]);
    click(nested_cards[1], false, true);
    check_counter("2 selected");
    click(nested_cards[1]); // Keep only the clicked article from the selection.
    assert(grid.selected_count() == 1 && grid.is_selected(static_cast<Card&>(*grid.children[1])));
    check_counter("1 selected");
    click(nested_cards[1], false, true); // Ctrl+click still deselects it.
    assert(!grid.selected_count());
    check_counter(nullptr);
    click(nested_cards[0]);
    choose(open(0), 41); // Modify the single selected inventory article.
    assert(editor.article_editor && editor.article_editor->record.number == "B");
    editor.article_editor->name.content = "Blue pen";
    click(nested_cards.back());
    settle();
    assert(editor.article_editor->location_editor->code.content == "00B.001.001");
    editor.article_editor->location_editor->quantity.content = "8";
    settle();
    click(controls.back());
    settle();
    click(controls.back());
    settle();
    assert(inventory.rows.back().record.name == "Blue pen" && inventory.dirty);
    assert(editor.articles.at("B").article.name == "Blue pen" && !editor.is_dirty());
    assert(editor.articles.at("B").article.stock().free_qty == 8 && inventory.rows.back().record.stock().free_qty == 8);
    assert(!editor.article_editor && editor.modal.open && grid.selected_count() == 1);
    click(nested_cards[1], false, true);
    choose(open(0), 113); // Multi-select Remove removes both B (including repeat) and A.
    assert(grid.children.size() == 1 && !grid.selected_count() && editor.is_dirty());
    check_counter(nullptr);
    assert(order.items.size() == 4 && inventory.rows.size() == 2);
    frame(view, bounds, {}, Event::Escape);
    settle();
    assert(editor.discard.modal.open);
    click(controls.back());
    settle();
    settle();
    assert(!view.editor && order.items.size() == 4);
    view.handle_menu_action(order, "modify");
    settle();
    choose(open(2), 41); // Unknown code cannot open an inventory editor.
    assert(view.editor->article_menu.is_open() && !view.editor->article_editor);
    frame(view, bounds, {}, Event::Escape);
    settle();
    assert(view.editor && !view.editor->article_menu.is_open());
    choose(open(0), 103);
    assert(view.editor->is_dirty() && order.items.size() == 4);
    click(controls.back());
    settle();
    assert(!view.editor && order.formatted_items() == "1 x A\n4 x D" && inventory.rows.size() == 2);

    order.items = { { "B", 3 }, { "A", 1 }, { "B", 2 }, { "D", 4 }, { "A", 1 } };
    view.handle_menu_action(order, "modify");
    settle();
    click(nested_cards[0]);
    click(nested_cards[1], false, true);
    click(nested_cards[2], false, true);
    choose(open(0), 82);
    auto& mixed = view.editor->picker->selected;
    assert(mixed.size() == 3 && mixed[2]->article.stock().free_qty == 0 && mixed[2]->value() == 4);
    assert(mixed[0]->in_inventory && !mixed[2]->in_inventory);
    mixed[0]->content = "2";
    mixed[1]->content = "4";
    click(controls.back());
    settle();
    assert(view.editor->is_dirty() && order.items.size() == 5);
    click(controls.back());
    settle();
    assert(!view.editor && order.formatted_items() == "2 x B\n1 x A\n4 x D\n3 x A");
    assert(inventory.rows.front().record.stock().free_qty == 4 && inventory.rows.back().record.stock().free_qty == 8);

    Order empty_order;
    OrderEditor empty_editor(empty_order);
    OrderEditor::Columns empty_columns(empty_editor);
    assert(empty_columns.items.children.at(1).get() == &empty_editor.article_grid);
    assert(empty_editor.article_grid.grid().children.empty());
    const auto empty_label = Grid::empty_text();
    assert(empty_label.content == "Empty" && empty_label.options.bold && empty_label.options.profile == Profile::TextDisabled);
}

static void test_order_article_picker() {
    using namespace demo;
    InventoryView inventory({ { "A", "Tray", 1, 2, 3, 4, { { "00A.001.001", 9 } } },
        { "B", "Pen", 1, 2, 3, 4, { { "00B.001.001", 2, 8 }, { "00B.001.002", 3 } } },
        { "C", "Lamp", 1, 2, 3, 4, { { "00C.001.001", 1 } } },
        { "D", "Folder", 1, 2, 3, 4, { { "00D.001.001", 0, 7 } } } });
    inventory.search.content = "Tray";
    inventory.search.update(0, true);
    inventory.refresh();
    OrderDialogs view({ Order{ .items = { { "A", 1 }, { "A", 2 } } } }, { .inventory = &inventory });
    auto& order = view.rows.front().record;
    const Rectangle bounds{ 0, 0, 1100, 760 };
    auto settle = [&] { for (int i = 0; i < 12; ++i) frame(view, bounds, {}, Event::None); };
    auto click = [&](Rectangle r, bool ctrl = false) {
        const Vector2 p{ r.x + 8, r.y + 8 };
        ctrl_held = ctrl;
        frame(view, bounds, p, Event::Press);
        frame(view, bounds, p, Event::Release);
        ctrl_held = false;
    };
    auto open = [&] {
        settle();
        assert(view.editor->add.options.profile == Profile::Primary && !view.editor->add.options.disabled);
        click(controls.at(6));
        settle();
        assert(view.editor->picker && view.editor->picker->dialog.next.options.disabled);
    };
    auto back = [&] { click(controls.at(controls.size() - 2)); };
    push_style_color(ColorSlot::Text, { 231, 231, 231 });
    push_style_color(ColorSlot::TextDisabled, { 111, 111, 111 });
    auto check_progress = [&](bool last) {
        const auto button = controls.back();
        assert(dot_count >= 2 && previous_dot.y == dot.y && dot.x - previous_dot.x == 10);
        assert(dot.y > button.y + button.height && dot.x + dot.width == button.x + button.width);
        assert(previous_dot_color.r == (last ? 111 : 231) && dot_color.r == (last ? 231 : 111));
    };
    view.handle_menu_action(order, "modify");
    open();
    check_progress(false);
    auto& editor = *view.editor;
    auto& picker = *editor.picker;
    auto& catalog = picker.catalog;
    auto& dialog = picker.dialog;
    auto& grid = catalog.cards.grid();
    assert(catalog.rows.size() == 3 && catalog.rows.front().record.number == "B");
    assert(dialog.back.label.text() == "Cancel" && dialog.next.label.text() == "Next");
    assert(dialog.next.options.profile == Profile::Primary && controls.back().x > panel.x + panel.width / 2);
    const auto full = panel;
    const float mask_x = controls.at(8).x;
    click(controls.back());
    click(nested_cards.back()); // Out of stock, even though seven pieces are allocated.
    assert(dialog.step == 0 && !grid.selected_count() && dialog.next.options.disabled);
    left_shift_held = true;
    const Vector2 start{ nested_cards[2].x + 1, nested_cards[2].y + 1 };
    const Vector2 end{ nested_cards.back().x + 20, nested_cards.back().y + 20 };
    frame(view, bounds, start, Event::Press);
    frame(view, bounds, end, Event::Release);
    left_shift_held = false;
    assert(grid.selected_count() == 1 && !dialog.next.options.disabled);
    click(nested_cards[1], true); // B, in addition to C.
    assert(grid.selected_count() == 2);
    click(controls.at(8)); // Mask dropdown in the child modal.
    settle();
    assert(dialog.modal.child_popup);
    click({ panel.x, panel.y + 31 });
    settle();
    assert(catalog.masks.selected_index() == 1 && dynamic_cast<DetailedArticleCard*>(grid.children.front().get()));
    assert(grid.selected_count() == 2 && inventory.masks.selected_index() == 0);
    catalog.search.content = "Lamp";
    catalog.search.update(0, true);
    settle();
    assert(grid.children.size() == 1 && grid.selected_count() == 1 && catalog.selected_count() == 2);
    click(controls.back());
    assert(dialog.step == 1 && picker.selected.size() == 2);
    frame(view, bounds, {}, Event::Escape); // Ignore input while sliding.
    assert(panel.width < full.width && panel.width > 440 && panel.height < full.height);
    assert(nested_inputs.front().x < mask_x); // Outgoing mask slides left.
    settle();
    assert(panel.width == 440 && dialog.step == 1 && dialog.progress == 1);
    assert(dialog.back.label.text() == "Back" && dialog.next.label.text() == "Add");
    check_progress(true);
    auto& pen = *picker.selected.front();
    assert(pen.article.number == "B" && pen.value() == 1 && picker.valid());
    click(nested_inputs.front());
    assert(g_ctx.focused_input_id == pen.id);
    pen.cursor = 1;
    pen.sel_anchor = 0;
    paste = "6";
    frame(view, bounds, {}, Event::None);
    paste = nullptr;
    assert(!picker.valid() && pen.show_error_border() && dialog.next.options.disabled);
    click(controls.back());
    assert(!dialog.modal.closing && !editor.is_dirty());
    for (auto bad : { "", "0", "-1", "1.5", "4294967296" }) {
        pen.content = bad;
        assert(!picker.valid());
    }
    pen.content = "5";
    frame(view, bounds, {}, Event::None);
    assert(picker.valid() && !dialog.next.options.disabled);
    back();
    frame(view, bounds, {}, Event::None);
    assert(dialog.step == 0 && panel.width > 440 && panel.width < full.width);
    const float returning_x = nested_inputs.front().x;
    frame(view, bounds, {}, Event::None);
    assert(nested_inputs.front().x > returning_x); // Incoming mask slides right.
    settle();
    assert(dialog.back.label.text() == "Cancel" && catalog.search.query() == "Lamp");
    check_progress(false);
    pop_style_color(2);
    assert(panel.width == full.width && panel.height == full.height && catalog.selected_count() == 2);
    click(controls.back());
    settle();
    assert(picker.selected.front()->value() == 5);
    click(controls.back());
    settle();
    assert(!editor.picker && editor.is_dirty() && editor.article_grid.grid().children.size() == 3);
    assert(editor.articles.at("B").requested == 5 && editor.articles.at("C").requested == 1);
    assert(order.items.size() == 2 && inventory.search.query() == "Tray");
    open();
    assert(editor.picker->catalog.rows.size() == 1);
    back(); // Cancel this picker only.
    settle();
    assert(!editor.picker && editor.added_items.size() == 2);
    frame(view, bounds, {}, Event::Escape);
    settle();
    assert(editor.discard.modal.open);
    click(controls.back());
    settle();
    settle();
    assert(!view.editor && order.items.size() == 2);

    view.handle_menu_action(order, "modify");
    open();
    click(nested_cards[1]);
    click(controls.back());
    settle();
    click(controls.back());
    settle();
    view.editor->article_targets = { "B" };
    view.editor->remove_articles();
    assert(!view.editor->is_dirty());
    view.editor->article_targets = { "A" };
    view.editor->remove_articles();
    open();
    assert(view.editor->picker->catalog.rows.size() == 4);
    click(nested_cards[0]);
    click(nested_cards[1], true);
    click(controls.back());
    settle();
    frame(view, bounds, {}, Event::Escape);
    settle();
    assert(view.editor->picker->dialog.step == 0 && !view.editor->discard.modal.open);
    click(controls.back());
    settle();
    view.editor->picker->selected[0]->content = "4";
    click(controls.back());
    settle();
    // Both the replacement and the new article can be edited before order Apply.
    auto& pending = *view.editor;
    pending.article_targets = { "A", "B" };
    pending.picker.emplace(pending.article_targets, pending.articles);
    settle();
    assert(pending.picker->selected.front()->value() == 4 && pending.picker->selected.back()->value() == 1);
    pending.picker->selected.front()->content = "3";
    pending.picker->selected.back()->content = "5";
    click(controls.back());
    settle();
    assert(order.formatted_items() == "1 x A\n2 x A");
    click(controls.back()); // Apply replaces both old A rows and appends B once.
    settle();
    assert(!view.editor && order.formatted_items() == "3 x A\n5 x B");
    assert(inventory.rows.front().record.stock().free_qty == 9 && inventory.rows.back().record.stock().allocated_qty == 7);
}

static void test_orders() {
    using namespace demo;
    using namespace std::chrono;
    struct Dialogs : OrdersView {
        using OrdersView::OrdersView;
        void render(Rectangle bounds) override { render_dialogs(bounds); }
    };
    Dialogs view({ { "ORD-5", OrderStatus::Inactive, sys_days{ 2026y/May/1 }, std::nullopt,
        { { "2000000000022", 5 }, { "2000000000015", 3 } }, "Via Roma 1", "alex@example.com", "Alex" } });
    auto& card = dynamic_cast<OrderCard&>(*view.cards.grid().children.front());
    auto& order = card.order;
    const Rectangle bounds{ 0, 0, 640, 680 };
    auto open = [&] {
        mouse = { 10, 10 };
        card.on_right_click();
        assert(view.context_menu->target == &order);
        view.context_menu->menu.animated = false;
    };
    auto choose = [&](float y) {
        auto& menu = view.context_menu->menu;
        frame(menu, bounds, { 65, y }, Event::Press);
        frame(menu, bounds, { 65, y }, Event::Release);
        return menu.take_selection();
    };
    float y = 61;
    for (auto expected : { order.number, order.recipient_name, order.recipient_address,
        order.recipient_email, order.formatted_items(), order.to_quoted_row() }) {
        open();
        assert(!choose(30));
        auto choice = choose(y);
        assert(choice);
        view.handle_menu_action(order, choice->key);
        assert(clipboard == expected);
        y += 31;
    }
    auto settle = [&] { for (int i = 0; i < 10; ++i) frame(view, bounds, {}, Event::None); };
    auto click = [&](Rectangle r) {
        Vector2 p{ r.x + 8, r.y + 8 };
        frame(view, bounds, p, Event::Press);
        frame(view, bounds, p, Event::Release);
    };
    auto request = [&](const char* label, const char* message) {
        open();
        const auto action = choose(71);
        assert(action && action->label.text() == label);
        view.handle_menu_action(order, action->key);
        settle();
        assert(view.confirmation.modal.open && view.confirmation.message == message);
        assert(view.confirmation.cancel.label.text() == "Cancel" && view.confirmation.yes.label.text() == "Confirm");
        assert(controls.size() == 2);
    };
    request("Allocate", "Allocate order #ORD-5?");
    assert(!order.activated_at && view.refresh().inactive_count == 1);
    click(controls.front());
    settle();
    assert(!view.pending_status && !order.activated_at && order.status == OrderStatus::Inactive);
    request("Allocate", "Allocate order #ORD-5?");
    click(controls.back());
    settle();
    assert(view.refresh().allocated_count == 1 && order.activated_at);
    const auto activated = order.activated_at;
    request("Deallocate", "Deallocate order #ORD-5?");
    frame(view, bounds, {}, Event::Escape);
    settle();
    assert(!view.pending_status && order.activated_at == activated && order.status == OrderStatus::Allocated);
    request("Deallocate", "Deallocate order #ORD-5?");
    click(controls.back());
    settle();
    assert(view.refresh().inactive_count == 1 && !order.activated_at);
    open();
    auto action = choose(102);
    assert(action && action->key == "modify");
    view.handle_menu_action(order, action->key);
    frame(view, { 0, 0, 1100, 760 }, {}, Event::None);
    assert(panel.width == 920 && controls.size() == 8 && nested_cards.size() == 2);
    assert(view.editor->add.options.disabled); // No inventory attached to this view.
    assert(controls[6].x + controls[6].width == nested_cards[1].x + nested_cards[1].width);
    assert(nested_cards.front().y == controls[6].y + controls[6].height + OrderEditor::field_gap);
    const auto status_height = IconedText(Lucide::badge_check, "Status").measure(280, 100).height;
    assert(controls[6].y + status_height + OrderEditor::field_gap == controls[0].y);
    assert(nested_cards[0].x > controls[0].x + controls[0].width);
    assert(nested_cards[1].x > nested_cards[0].x + nested_cards[0].width && nested_cards[1].y == nested_cards[0].y);
    frame(view, { 0, 0, 420, 740 }, {}, Event::None);
    assert(controls.size() == 8 && nested_cards.size() == 2);
    assert(nested_cards[0].y > controls[5].y + controls[5].height && nested_cards[1].y > nested_cards[0].y);
    settle();
    assert(controls.size() == 8 && !view.editor->is_dirty() && nested_cards.size() == 2);
    assert(nested_cards[0].x > controls[0].x + controls[0].width && nested_cards[1].y > nested_cards[0].y);
    assert(view.editor->activated_at.unit.text().empty());
    click(controls[0]);
    assert(g_ctx.deferred_overlays.empty() && view.editor->status.selected_index() == 0);
    click(controls[2]);
    assert(!g_ctx.focused_input_id && view.editor->activated_at.unit.text().empty());
    assert(view.editor->activated_at.options.hint == Order::not_activated);
    paste = "2026-05-02 12:45";
    frame(view, bounds, {}, Event::None);
    paste = nullptr;
    assert(controls.size() == 8 && !view.editor->is_dirty() && view.editor->activated_at.content.empty());
    view.editor->recipient_name.content = "Alex Brown";
    settle();
    assert(controls.size() == 9 && view.editor->is_dirty());
    click(controls.back());
    settle();
    assert(!view.editor && order.recipient_name == "Alex Brown" && !order.activated_at);
    assert(view.refresh().inactive_count == 1 && view.refresh().allocated_count == 0);
    view.handle_menu_action(order, "status");
    settle();
    click(controls.back());
    settle();
    view.handle_menu_action(order, "modify");
    settle();
    assert(view.editor->activated_at.unit.text() == "UTC" && view.editor->activated_at.value() == order.activated_at);
    view.editor->recipient_name.content = "Discard me";
    frame(view, bounds, {}, Event::Escape);
    assert(view.editor->discard.modal.open && order.activated_at);
    assert(view.editor->discard.message == "Your changes to this order will be lost.");
    settle();
    click(controls.back());
    settle();
    settle();
    assert(!view.editor && order.activated_at && !is_input_blocked());

    // More rows must never stretch or scroll the editor itself.
    for (int i = 0; i < 20; ++i) order.items.push_back({ std::to_string(i), 1 });
    view.handle_menu_action(order, "modify");
    view.editor->modal.opacity = 1.0f;
    view.editor->recipient_name.content = "Alex Smith";
    settle();
    assert(controls.size() == 9 && grid_thumb.height > 0 && thumb.height == 0);
    const auto fixed = controls;
    const auto first = nested_cards.front();
    auto& scroll = view.editor->article_grid.scroll;
    frame(view, bounds, { fixed[0].x + 8, fixed[0].y + 8 }, Event::None, -1);
    assert(scroll.scroll_y == 0 && view.editor->modal.scroll.scroll_y == 0);
    frame(view, bounds, { first.x + 8, first.y + 8 }, Event::None, -1);
    assert(scroll.scroll_y > 0 && nested_cards.front().y < first.y);
    assert(view.editor->modal.scroll.scroll_y == 0 && controls.size() == fixed.size());
    for (std::size_t i = 0; i < fixed.size(); ++i)
        assert(controls[i].x == fixed[i].x && controls[i].y == fixed[i].y);
    const float offset = scroll.scroll_y;
    frame(view, bounds, {}, Event::None);
    assert(scroll.scroll_y == offset);
    frame(view, { 0, 0, 420, 400 }, {}, Event::None);
    assert(controls.size() == 5 && thumb.height == 0);
    view.editor->compact_stacked.active_tab_id = view.editor->compact_stacked.tabs.back().tab_id;
    frame(view, { 0, 0, 420, 400 }, {}, Event::None);
    assert(controls.size() == 3 && grid_thumb.height > 0 && thumb.height == 0);
    view.editor.reset();
    frame(view, bounds, {}, Event::None);
}

static void test_invoice_dialogs() {
    using namespace demo;
    using namespace std::chrono;
    struct Dialogs : InvoicesView {
        using InvoicesView::InvoicesView;
        void render(Rectangle bounds) override { render_dialogs(bounds); }
    };
    const auto original = sys_days{ 2026y/May/12 } + 10h + 30min;
    Dialogs view({ { "INV-32", "Design", 10, InvoiceStatus::Unpaid, "$", "A", original } },
        { .customers = { "A", "B" }, .services = { "Design", "Web" } });
    auto& invoice = dynamic_cast<InvoiceCard&>(*view.cards.grid().children.front()).invoice;
    auto step = [&](Vector2 p = {}, Event e = Event::None) {
        frame(view, { 0, 0, 640, 400 }, p, e);
    };
    auto settle = [&] { for (int i = 0; i < 10; ++i) step(); };
    auto click = [&](Rectangle r) {
        Vector2 p{ r.x + 8, r.y + 8 };
        step(p, Event::Press);
        step(p, Event::Release);
    };
    view.handle_menu_action(invoice, "modify");
    settle();
    assert(controls.size() == 6 && is_input_blocked());
    const auto cancel = controls.back();
    assert(cancel.width == 96 && cancel.x == controls[0].x);
    assert(view.editor->cancel.options.profile == Profile::Neutral && !view.editor->is_dirty());
    click(cancel);
    settle();
    assert(!view.editor && !is_input_blocked());
    view.handle_menu_action(invoice, "modify");
    settle();
    click(controls[0]);
    settle();
    assert(view.editor->modal.child_popup);
    click({ panel.x + 12, panel.y + 39, 20, 20 });
    settle();
    assert(invoice.customer == "A" && !view.editor->modal.child_popup);
    assert(view.editor->customer.selected_item()->text() == "B" && view.editor->is_dirty());
    assert(controls.size() == 7 && controls[5].x == cancel.x);
    const auto apply = controls.back();
    assert(apply.width == 96 && apply.x + apply.width == controls[0].x + controls[0].width);
    assert(apply.y == controls[5].y && !view.editor->apply.options.disabled);

    click(controls[3]);
    auto& amount = view.editor->amount;
    assert(g_ctx.focused_input_id == amount.id);
    amount.sel_anchor = 0;
    amount.cursor = static_cast<int>(amount.content.size());
    for (auto bad : { "8.123", "8xyz", "9\n0", "-4" }) {
        paste = bad;
        step();
        assert(amount.content == "10.00" && amount.sel_anchor == 0 && amount.cursor == 5);
    }
    paste = "8.25";
    step();
    paste = nullptr;
    assert(amount.value() == 8.25 && invoice.price == 10 && view.refresh().unpaid_total == 10);
    amount.sel_anchor = 0;
    typed = "1x2..3a45";
    step();
    assert(amount.content == "12.34" && invoice.price == 10);
    click(controls[4]);
    auto& issued = view.editor->issued_at;
    assert(g_ctx.focused_input_id == issued.id);
    issued.sel_anchor = 0;
    issued.cursor = static_cast<int>(issued.content.size());
    paste = "2026-02-29 12:34";
    step();
    paste = nullptr;
    assert(issued.content == "2026-05-12 10:30" && issued.sel_anchor == 0 && issued.cursor == 16);
    typed = "2024-02-29 12:";
    step();
    assert(view.editor->apply.options.disabled && invoice.issued_at == original);
    assert(!issued.show_error_border());
    click(apply);
    assert(view.editor && !view.editor->modal.closing && issued.show_error_border());
    assert(invoice.customer == "A" && invoice.price == 10);
    click(controls[4]);
    issued.cursor = issued.sel_anchor = static_cast<int>(issued.content.size());
    typed = "34";
    step();
    assert(!view.editor->apply.options.disabled);
    assert(issued.value() == sys_days{ 2024y/February/29 } + 12h + 34min);
    issued.sel_anchor = 5;
    issued.cursor = 7;
    typed = "03";
    step();
    assert(issued.content == "2024-03-29 12:34" && invoice.issued_at == original);
    click(cancel);
    settle();
    assert(view.editor->discard.modal.open && controls.size() == 9 && !issued.show_error_border());
    click(apply); // The editor underneath the confirmation must be blocked.
    assert(invoice.price == 10 && view.editor->discard.modal.open);
    click(controls[7]); // Keep editing
    settle();
    assert(view.editor && !view.editor->discard.modal.open && view.editor->is_dirty());
    assert(amount.value() == 12.34 && invoice.price == 10 && invoice.issued_at == original);
    click(apply);
    assert(invoice.customer == "B" && invoice.price == 12.34 && view.refresh().unpaid_total == 12.34);
    assert(invoice.issued_at == sys_days{ 2024y/March/29 } + 12h + 34min);
    settle();
    assert(!view.editor && !is_input_blocked());

    view.handle_menu_action(invoice, "modify");
    settle();
    view.editor->amount.clear();
    step();
    assert(controls.size() == 7 && view.editor->apply.options.disabled);
    step({}, Event::Escape);
    settle();
    assert(view.editor->discard.modal.open && !view.editor->modal.closing);
    step({}, Event::Escape);
    settle();
    assert(view.editor && !view.editor->discard.modal.open && view.editor->amount.content.empty());
    view.editor->status.select(1);
    click(cancel);
    settle();
    click(controls.back()); // Discard the incomplete draft.
    settle();
    settle();
    assert(!view.editor && !is_input_blocked() && invoice.price == 12.34 && invoice.status == InvoiceStatus::Unpaid);
    view.handle_menu_action(invoice, "delete");
    settle();
    assert(controls.size() == 2 && !view.editor);
    click(controls[0]); // Cancel
    settle();
    assert(!view.pending_delete && invoice.price == 12.34);
    view.handle_menu_action(invoice, "delete");
    settle();
    step({}, Event::Escape);
    settle();
    assert(!view.pending_delete && view.refresh().unpaid_count == 1);
    view.handle_menu_action(invoice, "delete");
    settle();
    click(controls[1]); // Confirm
    settle();
    assert(!view.pending_delete && view.refresh().unpaid_count == 0);

    view.set_invoices({ { "INV-33", "Design", 1.125 } });
    auto& other = dynamic_cast<InvoiceCard&>(*view.cards.grid().children.front()).invoice;
    view.handle_menu_action(other, "modify");
    settle();
    assert(other.price == 1.125 && !view.editor->is_dirty() && view.editor->is_valid());
    click(controls[3]);
    view.editor->amount.sel_anchor = 0;
    view.editor->amount.cursor = static_cast<int>(view.editor->amount.content.size());
    typed = "4.25";
    step();
    assert(controls.size() == 7 && !view.editor->apply.options.disabled);
    view.editor->amount.set_value(other.price);
    step();
    assert(controls.size() == 6 && !view.editor->is_dirty());
    view.editor->status.select(1);
    step();
    click(controls.back()); // Changing just status must preserve the undisplayed amount precision.
    settle();
    assert(!view.editor && !view.pending_delete && view.refresh().paid_count == 1);
    assert(other.price == 1.125 && other.issued_at == Invoice::no_issue_date);
}

static void test_unit_box_validation() {
    const Rectangle bounds{ 10, 10, 200, 36 };
    const Vector2 inside{ 20, 20 };
    push_style_color(ColorSlot::Error, { 229, 33, 38 });
    auto red = [] { return panel_border.r == 229 && panel_border.g == 33 && panel_border.b == 38; };
    auto check_blur = [&](UnitBox& box) {
        frame(box, bounds, {}, Event::None);
        assert(!box.is_valid() && !red());
        frame(box, bounds, inside, Event::Press);
        frame(box, bounds, inside, Event::Release);
        assert(g_ctx.focused_input_id == box.id && !red());
        frame(box, bounds, {}, Event::Press);
        assert(red() && box.show_error_border());
        frame(box, bounds, {}, Event::Release);
        assert(red());
    };
    UnitBox kg("kg", { .validator = [](std::string_view text) { return !text.empty(); } });
    check_blur(kg);
    kg.content = "4";
    frame(kg, bounds, {}, Event::None);
    assert(!red());
    frame(kg, bounds, inside, Event::Press);
    assert(kg.dragging && g_ctx.focused_input_id == kg.id);
    kg.options.disabled = true;
    const auto alpha = g_ctx.content_alpha;
    paste = "8";
    frame(kg, bounds, inside, Event::Held);
    paste = nullptr;
    assert(kg.content == "4" && !kg.dragging && !g_ctx.focused_input_id && !g_ctx.active_item_id);
    assert(g_ctx.input_order.empty() && g_ctx.content_alpha == alpha && !is_input_blocked());
    frame(kg, bounds, inside, Event::Release);
    kg.options.disabled = false;
    frame(kg, bounds, {}, Event::None);
    assert(g_ctx.input_order == std::vector<widget_id_t>{ kg.id });
    CurrencyBox amount;
    check_blur(amount);
    DateTimeBox date;
    date.content = "2024-02-";
    check_blur(date);
    frame(date, bounds, inside, Event::Press);
    assert(!red());
    frame(date, bounds, inside, Event::Release);
    g_ctx.focused_input_id = amount.id; // Focus transferred by keyboard navigation.
    frame(date, bounds, {}, Event::None);
    assert(red());
    date.content = "2024-02-29 08:15";
    frame(date, bounds, {}, Event::None);
    assert(!red() && date.is_valid());
    g_ctx.focused_input_id = 0;
    pop_style_color();
}

static void test_neutral_button() {
    ConfirmModal dialog;
    const Rectangle bounds{ 10, 10, 140, 38 };
    frame(dialog.cancel, bounds, {}, Event::None);
    assert(panel_color.a == 0 && panel_border.a > 0);
    frame(dialog.cancel, bounds, { 20, 20 }, Event::None);
    const auto hover_alpha = panel_color.a;
    assert(hover_alpha > 0 && hover_alpha < 32);
    frame(dialog.cancel, bounds, { 20, 20 }, Event::Press);
    assert(panel_color.a > hover_alpha && panel_color.a < 64);
    frame(dialog.cancel, bounds, { 20, 20 }, Event::Release);
}

static void test_combo_box() {
    std::size_t selected = 0;
    ComboBox combo({ "Base", Text("Other", { .color = Rgba{ 20, 40, 60, 180 } }) },
        { .on_select = [&](std::size_t index) { selected = index; } });
    const Rectangle field{ 10, 10, 157, 32 };
    auto click = [&](Vector2 p) {
        frame(combo, field, p, Event::Press);
        frame(combo, field, p, Event::Release);
    };
    assert(combo.selected_item()->text() == "Base");
    frame(combo, field, {}, Event::None); // Let the previous popup release its input block.
    combo.options.disabled = true;
    click({ 20, 20 });
    assert(!g_ctx.popup_active_this_frame && !g_ctx.any_item_hovered && !selected);
    combo.options.disabled = false;
    push_style_color(ColorSlot::FrameBg, { 0, 0, 0 });
    push_style_color(ColorSlot::FrameBgHovered, { 100, 0, 0 });
    frame(combo, field, { 20, 20 }, Event::None);
    assert(panel_color.r == 40); // At 30 Hz the input background moves 40% toward its target.
    frame(combo, field, { 20, 20 }, Event::None);
    assert(panel_color.r == 64);
    frame(combo, field, {}, Event::None);
    assert(panel_color.r == 38);
    pop_style_color(2);
    push_style_color(ColorSlot::Text, { 10, 30, 50 });
    click({ 20, 20 });
    assert(g_ctx.popup_active_this_frame);
    for (int i = 0; i < 6; ++i) frame(combo, field, {}, Event::None);
    assert(dot_count == 1 && dot.x + dot.width / 2 == panel.x + panel.width - 20);
    assert(dot.y + dot.height / 2 == panel.y + 20);
    assert(dot_color.r == 10 && dot_color.g == 30 && dot_color.b == 50 && dot_color.a == 178);
    frame(combo, field, { 40, 65 }, Event::None);
    assert(dot_count == 1 && dot_color.a == 255);
    click({ 40, 95 });
    assert(selected == 1 && combo.selected_index() == 1 && combo.selected_item()->text() == "Other");
    combo.select(2);
    assert(combo.selected_index() == 1);
    for (int i = 0; i < 6; ++i) frame(combo, field, {}, Event::None);
    assert(!dot_count);
    click({ 20, 20 });
    for (int i = 0; i < 6; ++i) frame(combo, field, {}, Event::None);
    assert(dot_count == 1 && dot.y + dot.height / 2 == panel.y + 51);
    assert(dot_color.r == 20 && dot_color.g == 40 && dot_color.b == 60 && dot_color.a == 180);
    combo.select(0);
    frame(combo, field, {}, Event::None);
    assert(dot_count == 1 && dot.y + dot.height / 2 == panel.y + 20);
    frame(combo, field, {}, Event::Escape);
    pop_style_color();
}

static void test_entity_multi_select() {
    using namespace demo;
    const Rectangle bounds{ 0, 0, 1000, 600 };
    constexpr float copy_offset = 51; // Below the heading and separator.
    constexpr float status1_offset = 92, status0_offset = 123;
    auto card_rects = [] {
        std::vector<Rectangle> result;
        for (const auto& r : controls) if (r.height > 40) result.push_back(r);
        return result;
    };
    auto run_flow = [&](auto& view, const char* expected_copy, const char* expected_delete_msg) {
        constexpr bool has_status = HasStatus<decltype(view.rows.front().record)>;
        constexpr float delete_offset = has_status ? 164 : 92;
        auto settle = [&] { for (int i = 0; i < 12; ++i) frame(view, bounds, {}, Event::None); };
        auto click = [&](Rectangle r, bool right = false, bool ctrl = false) {
            const Vector2 p{ r.x + 10, r.y + 10 };
            ctrl_held = ctrl;
            frame(view, bounds, p, right ? Event::RightPress : Event::Press);
            frame(view, bounds, p, right ? Event::RightRelease : Event::Release);
            ctrl_held = false;
        };
        auto open_multi = [&](Rectangle card) {
            click(card, true);
            assert(view.context_menu->menu.is_open() && view.context_menu->targets.size() == 2);
            settle();
            return panel;
        };
        settle();
        auto cards = card_rects();
        assert(cards.size() == 3);
        click(cards[0]);
        assert(view.cards.grid().selected_count() == 1);
        click(cards[1], false, true);
        assert(view.cards.grid().selected_count() == 2);
        click(cards[2], true);
        assert(view.context_menu->menu.is_open() && !view.cards.grid().selected_count());
        assert(view.context_menu->target == &view.rows.back().record && view.context_menu->targets.empty());
        settle();
        frame(view, bounds, {}, Event::Escape);
        settle();
        click(cards[0]);
        click(cards[1], false, true);

        auto menu = open_multi(cards[0]);
        click(menu); // Clicking the heading leaves the menu open.
        assert(view.context_menu->menu.is_open());
        click({ menu.x + 10, menu.y + copy_offset, 20, 20 });
        settle();
        assert(clipboard == expected_copy && view.cards.grid().selected_count() == 2);

        if constexpr (has_status) {
            menu = open_multi(cards[1]);
            click({ menu.x + 10, menu.y + status1_offset, 20, 20 });
            settle();
            if constexpr (std::is_same_v<decltype(view.rows.front().record), Order>) {
                assert(view.confirmation.modal.open && view.refresh().allocated_count == 1);
                click(controls[controls.size() - 2]);
                settle();
                assert(!view.pending_status && view.refresh().allocated_count == 1);
            }
            else assert(!view.confirmation.modal.open);
            menu = open_multi(cards[0]);
            click({ menu.x + 10, menu.y + status0_offset, 20, 20 });
            settle();
            if constexpr (std::is_same_v<decltype(view.rows.front().record), Order>) {
                assert(view.confirmation.modal.open && view.refresh().allocated_count == 1);
                frame(view, bounds, {}, Event::Escape);
                settle();
                assert(!view.pending_status && view.refresh().allocated_count == 1);
            }
            else assert(!view.confirmation.modal.open);
        }

        menu = open_multi(cards[0]);
        click({ menu.x + 10, menu.y + delete_offset, 20, 20 });
        settle();
        assert(view.confirmation.modal.open && view.confirmation.message == expected_delete_msg);
        click(controls[controls.size() - 2]); // Cancel keeps records and selection.
        settle();
        assert(view.rows.size() == 3 && view.cards.grid().selected_count() == 2);

        menu = open_multi(cards[0]);
        click({ menu.x + 10, menu.y + delete_offset, 20, 20 });
        settle();
        click(controls.back()); // Confirm deletes the selected records.
        settle();
        assert(view.rows.size() == 1 && !view.cards.grid().selected_count());
        assert(card_rects().size() == 1);
    };

    OrdersView orders({ { "ORD-1", OrderStatus::Inactive }, { "ORD-2", OrderStatus::Allocated },
        { "ORD-3", OrderStatus::Inactive } });
    run_flow(orders, "ORD-1,ORD-2", "Delete 2 orders?");
    assert(orders.rows.front().record.number == "ORD-3");

    OrdersView orders_status({ { "ORD-1", OrderStatus::Inactive }, { "ORD-2", OrderStatus::Inactive } });
    auto click_orders = [&](Rectangle r, bool right = false, bool ctrl = false) {
        ctrl_held = ctrl;
        frame(orders_status, bounds, { r.x + 10, r.y + 10 }, right ? Event::RightPress : Event::Press);
        frame(orders_status, bounds, { r.x + 10, r.y + 10 }, right ? Event::RightRelease : Event::Release);
        ctrl_held = false;
    };
    frame(orders_status, bounds, {}, Event::None);
    auto oc = card_rects();
    click_orders(oc[0]);
    click_orders(oc[1], false, true);
    auto confirm_all = [&](float offset, const char* message, int before) {
        auto settle = [&] { for (int i = 0; i < 12; ++i) frame(orders_status, bounds, {}, Event::None); };
        click_orders(oc[0], true);
        settle();
        click_orders({ panel.x + 10, panel.y + offset, 20, 20 });
        settle();
        assert(orders_status.confirmation.modal.open && orders_status.confirmation.message == message);
        assert(orders_status.refresh().allocated_count == before);
        click_orders(controls.back());
        settle();
        assert(!orders_status.pending_status && orders_status.cards.grid().selected_count() == 2);
    };
    confirm_all(status1_offset, "Allocate all selected orders (2)?", 0);
    assert(orders_status.refresh().allocated_count == 2 && orders_status.refresh().inactive_count == 0);
    confirm_all(status0_offset, "Deallocate all selected orders (2)?", 2);
    assert(orders_status.refresh().inactive_count == 2 && orders_status.refresh().allocated_count == 0);

    InvoicesView invoices({ { "INV-1", "A", 10, InvoiceStatus::Unpaid },
        { "INV-2", "B", 20, InvoiceStatus::Paid }, { "INV-3", "C", 30, InvoiceStatus::Unpaid } });
    run_flow(invoices, "INV-1,INV-2", "Delete 2 invoices?");
    assert(invoices.rows.front().record.number == "INV-3");

    InventoryView inventory({ { "A1", "Pen" }, { "A2", "Tray" }, { "A3", "Lamp" } });
    run_flow(inventory, "A1,A2", "Delete 2 articles?");
    assert(inventory.rows.front().record.number == "A3");
}

int main() {
    const Rgba red{ 210, 64, 64 };
    assert(!Label(Text("Red", { .color = red })).has_default_profile());
    assert(!Label(Icon(123, { .color = red })).has_default_profile());
    assert(!Label(IconedText(123, "Red", { .color = red })).has_default_profile());
    ContextMenu empty;
    empty.open_at({});
    assert(!empty.is_open());
    ContextMenu menu = { PassiveRow{}, CustomRow{}, "Other" };
    menu.animated = false;
    const auto size = menu.measure(400, 400);
    assert(size.width == 202 && size.height == 136);

    int calls = 0;
    TabsList tabs({
        .initial_tabs = {},
        .context_menu = menu,
        .on_select = [&](const std::string& title) {
            assert(title == "Reports");
            ++calls;
        }
    });
    const Rectangle bar = { 0, 0, 400, 32 };
    auto click = [&](Vector2 point) {
        frame(tabs, bar, point, Event::Press);
        frame(tabs, bar, point, Event::Release);
    };
    g_ctx.focused_input_id = 42;
    click({ 14, 14 });
    assert(tabs.options.context_menu.is_open() && !menu.is_open());
    assert(!g_ctx.focused_input_id && tabs.tabs.empty());
    click({ 20, 45 });
    assert(tabs.options.context_menu.is_open() && calls == 0);
    click({ 20, 100 });
    assert(!tabs.options.context_menu.is_open() && !tabs.options.context_menu.take_selection());
    assert(calls == 1 && tabs.tabs.size() == 1 && tabs.active_tab_title() == "Reports");
    assert(tabs.scroll_to_end && std::holds_alternative<IconedText>(tabs.tabs.front().label.value));

    // At the lower-right corner, open above the cursor and within the viewport.
    const Rectangle view = { 10, 10, 300, 300 };
    ContextMenu actions;
    actions.animated = false;
    actions.add("Copy", "number");
    actions.add("Copy", "amount");
    actions.open_at({ 300, 300 });
    frame(actions, view, { 200, 275 }, Event::Press);
    frame(actions, view, { 200, 275 }, Event::Release);
    const auto choice = actions.take_selection();
    assert(choice && choice->key == "amount" && !actions.take_selection());
    assert(!actions.is_open());

    actions.animated = true;
    for (Event dismiss : { Event::Escape, Event::Press, Event::RightPress }) {
        actions.open_at({ 20, 20 });
        frame(actions, view, { 250, 250 }, Event::None);
        assert(!g_ctx.deferred_overlays.empty());
        frame(actions, view, { 250, 250 }, dismiss);
        assert(actions.is_open());
        for (int i = 0; i < 5; ++i) frame(actions, view, {}, Event::None);
        assert(!actions.is_open() && !actions.take_selection() && !is_input_blocked());
    }
    test_folders();
    test_scroll();
    test_commands();
    test_combo_box();
    test_invoice_menu();
    test_invoice_dialogs();
    test_orders();
    test_new_order();
    test_order_article_border();
    test_grid_selection();
    test_grid_shift_box_selection();
    test_order_article_actions();
    test_order_article_picker();
    test_entity_multi_select();
    test_inventory();
    test_new_article();
    test_unit_box_validation();
    test_neutral_button();
}
