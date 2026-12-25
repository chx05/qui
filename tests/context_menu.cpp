// Keep simulated input separate from the other tests.
#include <qui/backend/scissor.hpp>
#include <qui/backend/shapes.hpp>
#include <qui/widgets/label.hpp>

#include <cassert>
#include <chrono>
#include <string>
#include <vector>

namespace {
    enum class Event { None, Press, Held, Release, Escape, RightPress, RightRelease };
    Event event;
    Vector2 mouse;
    float wheel;
    Rectangle panel, thumb;
    Color panel_color, panel_border;
    Rectangle dot;
    Color dot_color;
    int dot_count;
    int clip_depth;
    std::vector<Rectangle> controls, nested_cards;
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
            dot = r;
            dot_color = color;
            ++dot_count;
        }
        if (clip_depth == 1 && r.width == g_style.scrollbar_size) grid_thumb = r;
        else if (clip_depth == 1 && r.height > 10) controls.push_back(r);
        if (clip_depth == 2 && r.height > 40) nested_cards.push_back(r);
        if (clip_depth) return;
        if (r.width == g_style.scrollbar_size) thumb = r;
        else {
            panel = r;
            panel_color = color;
            panel_border = border;
        }
    }

    inline void clip(Rectangle) { ++clip_depth; }
    inline void unclip() { assert(clip_depth > 0); --clip_depth; }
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
    Dialogs view({ { "2000000000022", "Pen", 145, 12, 10, 9.5, 300, 25 } });
    auto& card = dynamic_cast<ArticleCard&>(*view.cards.grid().children.front());
    const Rectangle bounds{ 0, 0, 640, 680 };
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
    assert(controls.size() == 6 && !view.editor->is_dirty());
    view.editor->weight.clear();
    frame(view, bounds, {}, Event::None);
    assert(controls.size() == 7 && view.editor->apply.options.disabled);
    view.editor->weight.content = "10,5";
    frame(view, bounds, {}, Event::None);
    assert(!view.editor->apply.options.disabled);
    const Vector2 apply{ controls.back().x + 8, controls.back().y + 8 };
    frame(view, bounds, apply, Event::Press);
    frame(view, bounds, apply, Event::Release);
    settle();
    assert(!view.editor && card.record.weight_g == 10.5 && card.record.free_qty == 300 && card.record.allocated_qty == 25);
}

static void test_order_article_border() {
    using namespace demo;
    OrderArticle line{ { .number = "A", .free_qty = 5, .allocated_qty = 20 }, 6, true };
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
    line.article.free_qty = 0;
    assert(error_border({}));
    pop_style_color();
}

static void test_grid_selection() {
    using namespace demo;
    int clicks = 0, right_clicks = 0;
    Card first(Spacer(60, 60), { .on_click = [&] { ++clicks; }, .on_right_click = [&] { ++right_clicks; } });
    OrderArticle line{ { .number = "B", .free_qty = 1 }, 2, true };
    Grid grid({ .columns = 2, .virtualize_rows = true }, first, OrderArticleCard(line));
    auto& second = dynamic_cast<Card&>(*grid.children.back());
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
    assert(right_clicks == 0 && grid.take_context_cards().empty());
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
    assert(right_clicks == 1 && grid.take_context_cards() == grid.selected_cards());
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
    // Plain click on an already-selected card deselects just that card.
    click(b);
    frame(grid, bounds, b, Event::None);
    assert(grid.selected_count() == 1 && grid.is_selected(first) && !grid.is_selected(second) && second.draw_border.r == 229);
    // Ctrl+click still toggles in multi-selection.
    click(b, true);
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

static void test_order_article_actions() {
    using namespace demo;
    struct Dialogs : OrdersView {
        using OrdersView::OrdersView;
        void render(Rectangle bounds) override {
            g_ctx.overlay_bounds = bounds;
            render_dialogs(bounds);
        }
    };
    InventoryView inventory({ { "A", "Tray", 10, 20, 30, 40 }, { "B", "Pen", 1, 2, 3, 4 } });
    Dialogs view({ Order{ .items = { { "B", 3 }, { "A", 1 }, { "B", 2 }, { "D", 4 } } } },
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
    const float first_card_y = nested_cards.front().y;
    click(nested_cards[1]);
    frame(view, bounds, {}, Event::None);
    assert(dot_count == 1);
    assert(nested_cards.front().y - first_card_y < 0.01f && first_card_y - nested_cards.front().y < 0.01f);
    check_counter("1 selected");
    click(nested_cards[0], true);
    assert(!editor.article_menu.is_open() && grid.selected_count() == 1);
    click(nested_cards[0], false, true);
    check_counter("2 selected");
    click(nested_cards[2], true);
    assert(!editor.article_menu.is_open());
    assert(grid.selected_count() == 2 && !editor.is_dirty());
    auto multi = open(0);
    assert(multi.height == single.height + 10); // Header and divider replace Modify.
    choose(multi, 10); // Passive heading.
    assert(editor.article_menu.is_open());
    choose(multi, 51);
    assert(clipboard == "B,A" && grid.selected_count() == 2);
    click(nested_cards[2]); // Plain click on an unselected card resets selection to that card.
    assert(grid.selected_count() == 1 && grid.is_selected(static_cast<Card&>(*grid.children[2])));
    click(nested_cards[2]); // Plain click on the sole selected card deselects it.
    assert(!grid.selected_count());
    check_counter(nullptr);
    click(nested_cards[0]);
    click(nested_cards[1], false, true);
    check_counter("2 selected");
    click(nested_cards[1]); // Plain click on an already-selected card deselects just that card.
    assert(grid.selected_count() == 1 && grid.is_selected(static_cast<Card&>(*grid.children[0])));
    check_counter("1 selected");
    click(nested_cards[0], false, true); // Ctrl+click still deselects it.
    assert(!grid.selected_count());
    check_counter(nullptr);
    click(nested_cards[0]);
    choose(open(0), 41); // Modify the single selected inventory article.
    assert(editor.article_editor && editor.article_editor->record.number == "B");
    editor.article_editor->name.content = "Blue pen";
    settle();
    click(controls.back());
    settle();
    assert(inventory.rows.back().record.name == "Blue pen" && inventory.dirty);
    assert(editor.articles.at("B").article.name == "Blue pen" && !editor.is_dirty());
    assert(!editor.article_editor && editor.modal.open && grid.selected_count() == 1);
    click(nested_cards[1], false, true);
    choose(open(0), 82); // Multi-select Remove removes both B (including repeat) and A.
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
    choose(open(0), 72);
    assert(view.editor->is_dirty() && order.items.size() == 4);
    click(controls.back());
    settle();
    assert(!view.editor && order.formatted_items() == "1 x A\n4 x D" && inventory.rows.size() == 2);

    Order empty_order;
    OrderEditor empty_editor(empty_order);
    OrderEditor::Columns empty_columns(empty_editor);
    assert(empty_columns.items.children.at(1).get() == &empty_editor.article_grid);
    assert(empty_editor.article_grid.grid().children.empty());
    const auto empty_label = Grid::empty_text();
    assert(empty_label.content == "Empty" && empty_label.options.bold && empty_label.options.profile == Profile::TextDisabled);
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
    open();
    auto action = choose(71);
    assert(action && action->label.text() == "Mark as Allocated");
    view.handle_menu_action(order, action->key);
    assert(view.refresh().allocated_count == 1);
    open();
    action = choose(71);
    assert(action && action->label.text() == "Mark as Inactive");
    open();
    action = choose(102);
    assert(action && action->key == "modify");
    view.handle_menu_action(order, action->key);
    frame(view, { 0, 0, 1100, 760 }, {}, Event::None);
    assert(panel.width == 920 && controls.size() == 7 && nested_cards.size() == 2);
    assert(nested_cards[0].x > controls[0].x + controls[0].width);
    assert(nested_cards[1].x > nested_cards[0].x + nested_cards[0].width && nested_cards[1].y == nested_cards[0].y);
    frame(view, { 0, 0, 420, 740 }, {}, Event::None);
    assert(controls.size() == 7 && nested_cards.size() == 2);
    assert(nested_cards[0].y > controls[5].y + controls[5].height && nested_cards[1].y > nested_cards[0].y);
    auto settle = [&] { for (int i = 0; i < 10; ++i) frame(view, bounds, {}, Event::None); };
    auto click = [&](Rectangle r) {
        Vector2 p{ r.x + 8, r.y + 8 };
        frame(view, bounds, p, Event::Press);
        frame(view, bounds, p, Event::Release);
    };
    settle();
    assert(controls.size() == 7 && !view.editor->is_dirty() && nested_cards.size() == 2);
    assert(nested_cards[0].x > controls[0].x + controls[0].width && nested_cards[1].y > nested_cards[0].y);
    assert(view.editor->activated_at.unit.text().empty());
    click(controls[2]);
    assert(view.editor->activated_at.unit.text() == "UTC");
    assert(view.editor->activated_at.options.hint == DateTimeFormat::default_pattern);
    paste = "2026-05-02 12:45";
    frame(view, bounds, {}, Event::None);
    paste = nullptr;
    assert(controls.size() == 8 && view.editor->is_dirty() && !order.activated_at);
    view.editor->status.select(0);
    click(controls.back());
    settle();
    assert(!view.editor && order.formatted_activated_at() == "2026-05-02 12:45");
    assert(view.refresh().inactive_count == 1 && view.refresh().allocated_count == 0);
    view.handle_menu_action(order, "modify");
    settle();
    view.editor->activated_at.clear();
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
    assert(controls.size() == 8 && grid_thumb.height > 0 && thumb.height == 0);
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
    assert(controls.size() == 2 && grid_thumb.height > 0 && thumb.height == 0);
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
    auto card_rects = [] {
        std::vector<Rectangle> result;
        for (const auto& r : controls) if (r.height > 40) result.push_back(r);
        return result;
    };
    auto run_flow = [&](auto& view, const char* expected_copy, const char* expected_delete_msg,
        float copy_offset, float status1_offset, float status0_offset, float delete_offset) {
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
        click(cards[2], true); // Unselected card right-click must be blocked.
        assert(!view.context_menu->menu.is_open());

        auto menu = open_multi(cards[0]);
        click({ menu.x + 10, menu.y + copy_offset, 20, 20 });
        settle();
        assert(clipboard == expected_copy && view.cards.grid().selected_count() == 2);

        if (status1_offset >= 0) {
            menu = open_multi(cards[1]);
            click({ menu.x + 10, menu.y + status1_offset, 20, 20 });
            settle();
            menu = open_multi(cards[0]);
            click({ menu.x + 10, menu.y + status0_offset, 20, 20 });
            settle();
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
    run_flow(orders, "ORD-1,ORD-2", "Delete 2 orders?", 10, 51, 82, 123);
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
    click_orders(oc[0], true);
    for (int i = 0; i < 12; ++i) frame(orders_status, bounds, {}, Event::None);
    click_orders({ panel.x + 10, panel.y + 51, 20, 20 }); // Mark all as Allocated
    for (int i = 0; i < 12; ++i) frame(orders_status, bounds, {}, Event::None);
    assert(orders_status.refresh().allocated_count == 2 && orders_status.refresh().inactive_count == 0);
    click_orders(oc[0], true);
    for (int i = 0; i < 12; ++i) frame(orders_status, bounds, {}, Event::None);
    click_orders({ panel.x + 10, panel.y + 82, 20, 20 }); // Mark all as Inactive
    for (int i = 0; i < 12; ++i) frame(orders_status, bounds, {}, Event::None);
    assert(orders_status.refresh().inactive_count == 2 && orders_status.refresh().allocated_count == 0);

    InvoicesView invoices({ { "INV-1", "A", 10, InvoiceStatus::Unpaid },
        { "INV-2", "B", 20, InvoiceStatus::Paid }, { "INV-3", "C", 30, InvoiceStatus::Unpaid } });
    run_flow(invoices, "INV-1,INV-2", "Delete 2 invoices?", 10, 51, 82, 123);
    assert(invoices.rows.front().record.number == "INV-3");

    InventoryView inventory({ { "A1", "Pen" }, { "A2", "Tray" }, { "A3", "Lamp" } });
    run_flow(inventory, "A1,A2", "Delete 2 articles?", 10, -1, -1, 51);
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
    test_order_article_border();
    test_grid_selection();
    test_grid_shift_box_selection();
    test_order_article_actions();
    test_entity_multi_select();
    test_inventory();
    test_unit_box_validation();
    test_neutral_button();
}
