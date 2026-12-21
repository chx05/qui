#include "../Lib.hpp"

#include <cassert>

void check_modules(qui::UiContext& context);

int main() {
    check_modules(qui::g_ctx);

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
}
