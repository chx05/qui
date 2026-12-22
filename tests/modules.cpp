#include <qui/layout/aligned.hpp>
#include <qui/layout/grid.hpp>
#include <qui/layout/spacer.hpp>
#include <qui/widgets/detail/text_edit.hpp>

#include <cassert>

void check_modules(qui::UiContext& context) {
    assert(&context == &qui::g_ctx);

    qui::Spacer first(10, 12);
    qui::Grid grid({ .columns = 2, .gap_y = 4 }, first, qui::Spacer(10, 8));
    assert(grid.children[0].get() == &first);
    assert(grid.children[1].owned);
    grid.add(qui::Spacer(10, 5));
    assert(grid.measure(200, 200).height == 21);

    struct Probe : qui::Component {
        qui::LayoutSize size;
        bool flex_x = false, flex_y = false;
        Rectangle last{};
        Probe(qui::LayoutSize sz, bool fx = false, bool fy = false) : size(sz), flex_x(fx), flex_y(fy) {}
        qui::LayoutSize measure(float, float) override { return size; }
        void render(Rectangle bounds) override { last = bounds; }
        bool expands_x() const override { return flex_x; }
        bool expands_y() const override { return flex_y; }
    };
    Probe probe({ 40, 20 });
    qui::Aligned aligned({ .align = qui::Align::End, .align_y = qui::Align::Center }, probe);
    assert(aligned.child.get() == &probe && !aligned.expands_x() && !aligned.expands_y());
    assert(aligned.measure(200, 100).width == 40 && aligned.measure(200, 100).height == 20);
    aligned.render({ 10, 20, 200, 100 });
    assert(probe.last.x == 170 && probe.last.y == 60 && probe.last.width == 40 && probe.last.height == 20);
    aligned.options.align = qui::Align::Center;
    aligned.options.align_y = qui::Align::End;
    aligned.render({ 10, 20, 200, 100 });
    assert(probe.last.x == 90 && probe.last.y == 100 && probe.last.width == 40 && probe.last.height == 20);
    aligned.options.align = qui::Align::Stretch;
    aligned.options.align_y = qui::Align::Stretch;
    aligned.render({ 10, 20, 200, 100 });
    assert(probe.last.x == 10 && probe.last.y == 20 && probe.last.width == 200 && probe.last.height == 100);
    probe.flex_x = true;
    aligned.options.align = qui::Align::End;
    aligned.options.align_y = qui::Align::Start;
    aligned.render({ 10, 20, 200, 100 });
    assert(probe.last.x == 10 && probe.last.y == 20 && probe.last.width == 200 && probe.last.height == 20);
    qui::Aligned owned({ .align = qui::Align::End }, qui::Spacer(10, 10));
    assert(owned.child.owned);

    std::string text = "a\xc3\xa9 b";
    int cursor = 0, anchor = 0;
    float blink = 0;
    qui::detail::TextEdit edit{ text, cursor, anchor, blink };
    assert(edit.next_char_pos(1) == 3);
    assert(edit.prev_char_pos(3) == 1);
    assert(edit.prev_word_pos(4) == 0);
    assert(edit.next_word_pos(0) == 3);
}
