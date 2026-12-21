#include "../qui.hpp"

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
