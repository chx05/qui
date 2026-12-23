#pragma once

#include "../qui.hpp"
#include "entity_card.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <format>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

inline constexpr float page_padding = 16.0f;

template <typename Record>
struct EntityMask {
    const char* name;
    Child (*make_card)(Record&, EntityCardOptions<Record>);

    template <typename CardType>
    static constexpr EntityMask make(const char* name) {
        return { name, [](Record& record, EntityCardOptions<Record> options) {
            return make_child(CardType(record, options));
        } };
    }
};

inline ComboBox mask_selector(const auto& masks) {
    std::vector<Label> labels;
    for (const auto& mask : masks) labels.emplace_back(mask.name);
    return ComboBox(std::move(labels));
}

struct SearchQuery {
    std::string_view text;

    static bool equal(unsigned char a, unsigned char b) {
        return std::tolower(a) == std::tolower(b);
    }

    bool contains(std::string_view field) const {
        return std::search(field.begin(), field.end(), text.begin(), text.end(), equal) != field.end();
    }

    // Prefix-match statuses so "paid" doesn't also find "unpaid".
    bool status(std::string_view label) const {
        return text.size() <= label.size() && std::equal(text.begin(), text.end(), label.begin(), equal);
    }
};

inline Badge status_counter(StatusOption option, int count, std::string suffix = {}) {
    return Badge(std::format("{} {}{}", count, option.label, suffix), { .profile = option.profile });
}

template <typename... Badges>
Child status_controls(ComboBox& masks, float width, Badges... badges) {
    const float gap = 8.0f * g_ctx.dpi_scale;
    const float needed = (badges.measure(width, 0).width + ...) + (sizeof...(badges) - 1) * gap;
    if (needed > width)
        return make_child(VerticalList({ .gap = 8.0f }, masks, std::move(badges)...));
    if (needed + gap + masks.measure(width, 0).width > width)
        return make_child(VerticalList({ .gap = 8.0f }, masks,
            HorizontalList({ .gap = 8.0f, .align = Align::Center }, std::move(badges)...)));
    return make_child(HorizontalList({ .gap = 8.0f, .align = Align::Center }, masks, std::move(badges)...));
}

struct NoTotals {
    void add(const auto&) {}
    Child controls(ComboBox& masks, float) const { return make_child(masks); }
};

template <typename Options>
struct EntityView : Component {
    using Record = typename Options::Record;
    using Editor = typename Options::Editor;
    using Totals = typename Options::Totals;

    Options options;
    ComboBox masks = mask_selector(Options::masks);
    SearchBox search;
    ScrollableGrid cards;
    std::optional<Editor> editor;
    ConfirmModal confirmation;
    Record* pending_delete = nullptr;

    explicit EntityView(std::vector<Record> records = {}, Options opts = {})
        : options(std::move(opts)),
        search({ .hint = std::format("Search {}{}", Record::plural, options.search_require_enter ? " (Enter)" : ""),
            .width = 280.0f, .leading_icon = to_icon_codepoint(Lucide::search),
            .debounce_ms = options.search_debounce_ms, .require_enter = options.search_require_enter }),
        cards({ .min_column_width = options.min_card_width, .gap_x = options.gap, .gap_y = options.gap,
            .padding = page_padding, .virtualize_rows = true }) {
        set_records(std::move(records));
    }

    bool expands_x() const override { return true; }
    bool expands_y() const override { return true; }

    void set_records(std::vector<Record> records) {
        editor.reset();
        confirmation = {};
        pending_delete = nullptr;
        *context_menu = {};
        cards.clear();
        rows.clear();
        cards.scroll.scroll_y = 0;
        dirty = true;
        for (auto& value : records) add_record(std::move(value));
        refresh();
    }

    void add_record(Record value) {
        rows.push_back({ std::move(value), {} });
        dirty = true;
    }

    void confirm_delete(Record& record) {
        pending_delete = &record;
        confirmation.show("Delete", std::format("Delete {} {}?", Record::noun, record.formatted_number()));
    }

    void delete_record(const Record& record) {
        auto it = std::find_if(rows.begin(), rows.end(), [&](const Row& row) {
            return &row.record == &record;
        });
        if (it == rows.end()) return;
        if (editor && &editor->record == &record) editor.reset();
        if (pending_delete == &record) {
            pending_delete = nullptr;
            confirmation = {};
        }
        if (context_menu->target == &record) *context_menu = {};
        cards.clear();
        rows.erase(it);
        dirty = true;
    }

    void handle_menu_action(Record& record, std::string_view key) {
        if (key == "status") {
            if constexpr (HasStatus<Record>) {
                record.status = record.next_status();
                dirty = true;
            }
        }
        else if (key == "modify" || key == "delete") {
            *context_menu = {};
            if (key == "modify") options.open_editor(editor, record);
            else confirm_delete(record);
        }
        else EntityMenu<Record>::copy(record, key);
    }

    void invalidate_records() {
        dirty = true;
        cards.grid().invalidate_layout();
    }

    const Totals& refresh() {
        const bool mask_changed = mask_index != masks.selected_index();
        const bool filter_changed = filter != search.query();
        if (!dirty && !mask_changed && !filter_changed) return totals;

        if (filter_changed || mask_changed) cards.scroll.scroll_y = 0;
        mask_index = masks.selected_index();
        filter = search.query();
        // A status toggle without a filter only needs new totals. Keep the cached row layout.
        const bool rebuild = mask_changed || filter_changed || !filter.empty()
            || cards.grid().children.size() != rows.size();
        if (rebuild) {
            cards.clear();
            cards.grid().children.reserve(rows.size());
        }
        totals = {};
        const auto make_card = Options::masks[mask_index].make_card;
        for (auto& row : rows) {
            if (mask_changed) row.card = {};
            if (!Options::matches(row.record, filter)) continue;
            if (rebuild) {
                if (!row.card) row.card = make_card(row.record, { context_menu.get() });
                cards.add(*row.card);
            }
            totals.add(row.record);
        }
        dirty = false;
        return totals;
    }

    LayoutSize measure(float available_w, float available_h) override {
        return { available_w, available_h };
    }

    void render(Rectangle bounds) override {
        const float width = bounds.width - 2.0f * page_padding * g_ctx.dpi_scale;
        PageHeader header({ .title = options.title, .wrap = true, .align = Align::End }, search);
        header.below_title = refresh().controls(masks, width);
        VerticalList inset({ .padding_x = page_padding }, header);
        VerticalList layout({ .gap = 12.0f, .align = Align::Stretch }, inset);
        if (cards.grid().children.empty()) {
            layout.add(VerticalList({ .padding = page_padding },
                Text(std::format("No {}{}", filter.empty() ? "" : "matching ", Record::plural),
                    { .profile = Profile::TextDisabled })));
        }
        else layout.add(cards);
        layout.render(bounds);
        context_menu->menu.render();
        if (auto choice = context_menu->menu.take_selection())
            handle_menu_action(*context_menu->target, choice->key);
        render_dialogs(g_ctx.overlay_bounds.width > 0 ? g_ctx.overlay_bounds : bounds);
    }

    void render_dialogs(Rectangle parent) {
        if (editor) {
            if (editor->render_overlay(parent, !pending_delete)) invalidate_records();
            if (!editor->modal.open) editor.reset();
        }
        if (pending_delete) {
            if (confirmation.render_overlay(parent)) delete_record(*pending_delete);
            else if (!confirmation.modal.open) pending_delete = nullptr;
        }
    }

    // Cards and open editors borrow records. Erasing one must keep all other addresses stable.
    struct Row {
        Record record;
        Child card;
    };
    std::list<Row> rows;
    std::unique_ptr<EntityMenu<Record>> context_menu = std::make_unique<EntityMenu<Record>>();
    bool dirty = true;
    Totals totals;
    std::string filter;
    std::size_t mask_index = 0;
};

} // namespace demo
