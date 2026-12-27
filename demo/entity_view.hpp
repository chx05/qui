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
#include <type_traits>
#include <unordered_set>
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

inline Badge selection_badge(std::size_t count) {
    return Badge(std::format("{} selected", count), { .profile = Profile::TextDisabled });
}

template <typename Tools>
Child status_controls(Tools&& tools, float width, std::vector<Badge> badges) {
    if (badges.empty()) return make_child(std::forward<Tools>(tools));
    const float gap = 8.0f * g_ctx.dpi_scale;
    float needed = static_cast<float>(badges.size() - 1) * gap;
    for (auto& badge : badges) needed += badge.measure(width, 0).width;
    HorizontalList row({ .gap = 8.0f, .align = Align::Center });
    if (needed + gap + tools.measure(width, 0).width <= width) {
        row.add(std::forward<Tools>(tools));
        for (auto& badge : badges) row.add(std::move(badge));
        return make_child(std::move(row));
    }
    VerticalList column({ .gap = 8.0f }, std::forward<Tools>(tools));
    if (needed > width) {
        for (auto& badge : badges) column.add(std::move(badge));
    }
    else {
        for (auto& badge : badges) row.add(std::move(badge));
        column.add(std::move(row));
    }
    return make_child(std::move(column));
}

template <typename Tools, typename... Badges>
    requires (std::is_same_v<std::remove_cvref_t<Badges>, Badge> && ...)
Child status_controls(Tools&& tools, float width, std::size_t selected, Badges... badges) {
    std::vector<Badge> all;
    all.reserve(sizeof...(badges) + (selected ? 1 : 0));
    (all.push_back(std::move(badges)), ...);
    if (selected) all.push_back(selection_badge(selected));
    return status_controls(std::forward<Tools>(tools), width, std::move(all));
}

struct NoTotals {
    void add(const auto&) {}
    template <typename Tools>
    Child controls(Tools&& tools, float width, std::size_t selected = 0) const {
        return status_controls(std::forward<Tools>(tools), width, selected);
    }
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
    std::vector<Record*> pending_deletes;
    struct PendingStatus {
        std::size_t index;
        std::vector<Record*> targets;
    };
    std::optional<PendingStatus> pending_status;

    explicit EntityView(std::vector<Record> records = {}, Options opts = {})
        : options(std::move(opts)),
        search({ .hint = std::format("Search {}{}", Record::plural, options.search_require_enter ? " (Enter)" : ""),
            .width = 280.0f, .leading_icon = to_icon_codepoint(Lucide::search),
            .debounce_ms = options.search_debounce_ms, .require_enter = options.search_require_enter }),
        cards({ .min_column_width = options.min_card_width, .gap_x = options.gap, .gap_y = options.gap,
            .padding = page_padding, .virtualize_rows = true, .selectable = true }) {
        set_records(std::move(records));
    }

    bool expands_x() const override { return true; }
    bool expands_y() const override { return true; }

    void reset_confirmation() {
        confirmation = {};
        pending_delete = nullptr;
        pending_deletes.clear();
        pending_status.reset();
    }

    void set_records(std::vector<Record> records) {
        editor.reset();
        reset_confirmation();
        *context_menu = {};
        cards.clear();
        rows.clear();
        cards.scroll.scroll_y = 0;
        dirty = true;
        for (auto& value : records) add_record(std::move(value));
        refresh();
    }

    void add_record(Record value) {
        if constexpr (requires { value.set_status(value.status); }) value.set_status(value.status);
        rows.push_back({ std::move(value), {} });
        dirty = true;
    }

    void confirm_delete(Record& record) {
        reset_confirmation();
        pending_delete = &record;
        confirmation.show("Delete", std::format("Delete {} {}?", Record::noun, record.formatted_number()));
    }

    void confirm_delete(std::vector<Record*> records) {
        if (records.empty()) return;
        if (records.size() == 1) {
            confirm_delete(*records.front());
            return;
        }
        reset_confirmation();
        pending_deletes = std::move(records);
        confirmation.show("Delete", std::format("Delete {} {}?", pending_deletes.size(), Record::plural));
    }

    void delete_record(const Record& record) {
        delete_records_set({ &record });
    }

    void delete_records(const std::vector<Record*>& records) {
        if (records.empty()) return;
        delete_records_set({ records.begin(), records.end() });
    }

    void delete_records_set(const std::unordered_set<const Record*>& doomed) {
        if (doomed.empty()) return;
        if (editor && doomed.contains(&editor->record)) editor.reset();
        if (pending_status) {
            // Never confirm a different set of orders than the one shown.
            if (std::ranges::any_of(pending_status->targets, [&](Record* ptr) { return doomed.contains(ptr); }))
                reset_confirmation();
        }
        else {
            std::erase_if(pending_deletes, [&](Record* ptr) { return doomed.contains(ptr); });
            if (pending_delete ? doomed.contains(pending_delete) : pending_deletes.empty()) reset_confirmation();
        }
        if (context_menu->target && doomed.contains(context_menu->target)) *context_menu = {};
        for (Record* ptr : context_menu->targets) {
            if (doomed.contains(ptr)) { *context_menu = {}; break; }
        }
        if (std::erase_if(rows, [&](const Row& row) { return doomed.contains(&row.record); })) {
            cards.clear();
            dirty = true;
        }
    }

    void change_status(Record& record, auto next) {
        if (record.status == next) return;
        if constexpr (requires { record.set_status(next); }) record.set_status(next);
        else record.status = next;
        dirty = true;
    }

    void request_status(const std::vector<Record*>& targets, auto next) {
        if (targets.empty()) return;
        const auto index = static_cast<std::size_t>(next);
        const auto option = Record::statuses[index];
        if (!option.confirm) {
            for (Record* record : targets) change_status(*record, next);
            return;
        }

        const bool multi = targets.size() > 1;
        const auto action = option.action_label(multi);
        reset_confirmation();
        pending_status.emplace(index, targets);
        confirmation.yes.options.profile = Profile::Primary;
        confirmation.show(action, multi
            ? std::format("{} selected {} ({})?", action, Record::plural, targets.size())
            : std::format("{} {} {}?", action, Record::noun, targets.front()->formatted_number()));
        *context_menu = {};
    }

    void handle_menu_action(Record& record, std::string_view key) {
        if (key == "status") {
            if constexpr (HasStatus<Record>) request_status({ &record }, record.next_status());
        }
        else if (key == "modify" || key == "delete") {
            *context_menu = {};
            if (key == "modify") options.open_editor(editor, record);
            else confirm_delete(record);
        }
        else EntityMenu<Record>::copy(record, key);
    }

    void handle_multi_menu_action(const std::vector<Record*>& targets, std::string_view key) {
        if (key == "copy") SetClipboardText(EntityMenu<Record>::join_codes(targets).c_str());
        else if (key == "delete") {
            *context_menu = {};
            confirm_delete(targets);
        }
        else if constexpr (HasStatus<Record>) {
            for (std::size_t i = 0; i < std::size(Record::statuses); ++i) {
                if (key != "status:" + std::to_string(i)) continue;
                const auto next = static_cast<decltype(targets.front()->status)>(i);
                request_status(targets, next);
                return;
            }
        }
    }

    void invalidate_records() {
        dirty = true;
        cards.grid().invalidate_layout();
    }

    bool needs_refresh() const {
        return dirty || mask_index != masks.selected_index() || filter != search.query();
    }

    const Totals& refresh() {
        if (!needs_refresh()) return totals;
        const bool mask_changed = mask_index != masks.selected_index();
        const bool filter_changed = filter != search.query();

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

    virtual Child header_controls(float width) {
        return totals.controls(masks, width, cards.grid().selected_count());
    }

    Child header_with_action(float width, Button& action) {
        HorizontalList tools({ .gap = 8.0f, .align = Align::Center }, masks, action);
        const auto count = cards.grid().selected_count();
        if (tools.measure(width, 0).width > width)
            return totals.controls(VerticalList({ .gap = 8.0f }, masks, action), width, count);
        return totals.controls(std::move(tools), width, count);
    }

    // A picker can reuse the page layout without exposing editing or deletion commands.
    void render_content(Rectangle bounds, bool compact = false) {
        const float width = bounds.width - 2.0f * page_padding * g_ctx.dpi_scale;
        if (compact) {
            auto tools = header_controls(width);
            VerticalList header({ .gap = 6.0f, .align = Align::Stretch, .padding_x = page_padding }, *tools, search);
            VerticalList({ .gap = 0.0f, .align = Align::Stretch }, header, cards).render(bounds);
            return;
        }
        PageHeader header({ .title = options.title, .wrap = true, .align = Align::End }, search);
        header.below_title = header_controls(width);
        VerticalList inset({ .padding_x = page_padding }, header);
        VerticalList layout({ .gap = 12.0f, .align = Align::Stretch }, inset, cards);
        layout.render(bounds);
    }

    void render(Rectangle bounds) override {
        refresh();
        render_content(bounds);
        const auto context_cards = cards.grid().take_context_cards();
        if (context_cards.size() == 1) {
            context_menu->show(static_cast<EntityCard<Record>&>(*context_cards.front()).record);
        }
        else if (context_cards.size() > 1) {
            std::vector<Record*> selected;
            selected.reserve(context_cards.size());
            for (Card* card : context_cards)
                selected.push_back(&static_cast<EntityCard<Record>&>(*card).record);
            context_menu->show_multi(std::move(selected));
        }
        context_menu->menu.render();
        if (auto choice = context_menu->menu.take_selection()) {
            if (!context_menu->targets.empty()) {
                const auto selected = context_menu->targets;
                handle_multi_menu_action(selected, choice->key);
            }
            else if (context_menu->target) {
                handle_menu_action(*context_menu->target, choice->key);
            }
        }
        render_dialogs(g_ctx.overlay_bounds.width > 0 ? g_ctx.overlay_bounds : bounds);
    }

    void render_dialogs(Rectangle parent) {
        if (editor) {
            if (editor->render_overlay(parent, !confirmation.modal.open)) {
                if (editor->draft) add_record(editor->record);
                else invalidate_records();
            }
            if (!editor->modal.open) editor.reset();
        }
        if (!confirmation.modal.open) return;
        const bool confirmed = confirmation.render_overlay(parent);
        if (confirmation.modal.open) return;
        if (confirmed) {
            if constexpr (HasStatus<Record>) {
                if (pending_status) {
                    const auto next = static_cast<decltype(Record::status)>(pending_status->index);
                    for (Record* record : pending_status->targets) change_status(*record, next);
                }
            }
            if (pending_delete) delete_record(*pending_delete);
            else if (!pending_deletes.empty()) delete_records(std::exchange(pending_deletes, {}));
        }
        reset_confirmation();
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
