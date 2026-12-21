// Separate executable so simulated input never changes the other tests' inline functions.
#include <qui/backend/scissor.hpp>
#include <qui/backend/shapes.hpp>
#include <qui/widgets/label.hpp>

#include <cassert>

namespace {
    enum class Event { None, Press, Held, Release, Escape, RightPress };
    Event event;
    Vector2 mouse;
    float wheel;
    Rectangle panel, thumb;
    Color panel_color;
    int clip_depth;
}

namespace qui::detail {
    inline void skip_draw() {}
    inline void record_rect(Rectangle r, float, Color color, float = 0, Color = {}, float = 0,
        Vector2 = {}, Color = {}, Color = {}) {
        if (clip_depth) return;
        if (r.width == g_style.scrollbar_size) thumb = r;
        else {
            panel = r;
            panel_color = color;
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
#define IsKeyPressed(key) ((key) == KEY_ESCAPE && event == Event::Escape)
#define IsMouseButtonPressed(b) ((b) == MOUSE_BUTTON_LEFT ? event == Event::Press : event == Event::RightPress)
#define IsMouseButtonDown(b) (IsMouseButtonPressed(b) || ((b) == MOUSE_BUTTON_LEFT && event == Event::Held))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && event == Event::Release)
#define draw_sdf_rect record_rect
#define draw_sdf_line(...) skip_draw()
#define push_scissor clip
#define pop_scissor unclip
#include <qui/widgets/tabs_list.hpp>
#include <qui/widgets/combo_box.hpp>

using namespace qui;

static void frame(Component& component, Rectangle bounds, Vector2 position, Event input, float delta = 0) {
    begin_frame();
    mouse = position;
    event = input;
    wheel = delta;
    panel = thumb = {};
    component.render(bounds);
    assert(!g_ctx.bypass_popup_block);
    for (auto& draw : g_ctx.deferred_overlays) draw();
    assert(clip_depth == 0);
    end_frame();
}

struct CustomRow : ContextMenuEntry {
    LayoutSize measure() const override { return { 190, 45 }; }
    void draw(Rectangle bounds, bool, float, float) const override {
        assert(bounds.width == 190 && bounds.height == 45);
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
    assert(panel.width == 254 && panel.x == 56 && panel.height == 150 && panel.y == 140);
    click({ 110, 190 });
    assert(panel.width == 157 && panel.height == 102 && !tree.take_selection());
    click({ 200, 205 });
    assert(panel.height == 71);
    click({ 200, 240 });
    click({ 200, 240 });
    click({ 80, 230 }); // The tree guide is outside the indented item's hit area.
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

static void test_combo_box() {
    std::size_t selected = 0;
    ComboBox combo({ "Base", "Other" }, { .on_select = [&](std::size_t index) { selected = index; } });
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
    click({ 20, 20 });
    assert(g_ctx.popup_active_this_frame);
    click({ 40, 95 });
    assert(selected == 1 && combo.selected_index() == 1 && combo.selected_item()->text() == "Other");
    combo.select(2);
    assert(combo.selected_index() == 1);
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
}
