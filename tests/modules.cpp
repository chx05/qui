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

    std::string text = "a\xc3\xa9 b";
    int cursor = 0, anchor = 0;
    float blink = 0;
    qui::detail::TextEdit edit{ text, cursor, anchor, blink };
    assert(edit.next_char_pos(1) == 3);
    assert(edit.prev_char_pos(3) == 1);
    assert(edit.prev_word_pos(4) == 0);
    assert(edit.next_word_pos(0) == 3);
}
