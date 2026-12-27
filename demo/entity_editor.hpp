#pragma once

#include "../qui.hpp"
#include "entity_card.hpp"

#include <chrono>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

struct UtcDateTimeBox : DateTimeBox {
    std::string empty_hint;

    explicit UtcDateTimeBox(std::optional<std::chrono::sys_seconds> value, bool optional = false,
        std::string hint = {}) : empty_hint(std::move(hint)) {
        allow_empty = optional;
        if (value) set_value(*value);
        update_hint();
    }

    void update_hint() {
        const bool placeholder = content.empty() && !empty_hint.empty() && g_ctx.focused_input_id != id;
        options.hint = placeholder ? empty_hint : DateTimeFormat::default_pattern;
        if (placeholder && !unit.text().empty()) unit = Label{};
        if (!placeholder && unit.text().empty()) unit = Text("UTC", { .profile = Profile::TextDisabled, .bold = true });
    }

    void render(Rectangle bounds) override {
        update_hint();
        DateTimeBox::render(bounds);
    }
};

template <typename Record>
struct EntityEditor {
    // New records stay outside the view until submitted. Keep the reference stable across moves.
    std::unique_ptr<Record> draft;
    Record& record;
    Modal modal{ .width = 320.0f };
    ConfirmModal discard;
    ComboBox status;
    Button cancel{ "Cancel", { .width = 96.0f, .profile = Profile::Neutral } };
    Button apply{ "Apply", { .width = 96.0f } };
    bool applied = false;

    explicit EntityEditor(Record& value) : record(value), status(status_selector(value)) {
        discard.cancel.label = "Keep editing";
        discard.yes.label = "Discard";
        modal.show();
    }

    static ComboBox status_selector(const Record& value) {
        std::vector<Label> items;
        if constexpr (HasStatus<Record>) {
            for (auto option : Record::statuses) items.emplace_back(option.label);
            return ComboBox(std::move(items), { .selected = static_cast<std::size_t>(value.status) });
        }
        else return ComboBox({});
    }

    static ComboBox selector(const std::vector<std::string>& names, const std::string& value) {
        std::vector<Label> items;
        std::size_t selected = names.size();
        for (const auto& name : names) {
            if (value == name) selected = items.size();
            items.emplace_back(name);
        }
        if (selected == names.size()) items.emplace_back(value);
        return ComboBox(std::move(items), { .selected = selected });
    }

    virtual VerticalList fields() = 0;
    virtual bool fields_changed() const = 0;
    virtual bool is_valid() const = 0;
    virtual void save_fields() = 0;

    bool is_dirty() const {
        if constexpr (HasStatus<Record>) {
            if (!status.options.disabled && status.selected_index() != static_cast<std::size_t>(record.status)) return true;
        }
        return fields_changed();
    }

    bool apply_changes() {
        if ((!draft && !is_dirty()) || !is_valid()) return false;
        if constexpr (HasStatus<Record>) {
            if (!status.options.disabled)
                record.status = static_cast<decltype(record.status)>(status.selected_index());
        }
        save_fields();
        return true;
    }

    void request_cancel() {
        if (is_dirty()) discard.show("Discard changes?",
            std::format("Your changes to this {} will be lost.", Record::noun));
        else modal.close();
    }

    static constexpr float field_gap = 6.0f;

    template <typename T>
    static VerticalList field(Lucide icon, const char* name, T&& control) {
        return VerticalList({ .gap = field_gap, .align = Align::Stretch },
            IconedText(icon, name, { .profile = Profile::TextDisabled }),
            std::forward<T>(control));
    }

    // Evaluate the actions after the fields have handled this frame's input.
    struct Footer : SplitRow {
        EntityEditor& editor;

        explicit Footer(EntityEditor& editor)
            : SplitRow(editor.cancel, editor.apply), editor(editor) {}

        void render(Rectangle bounds) override {
            editor.apply.options.disabled = !editor.is_valid();
            right = editor.draft || editor.is_dirty() ? make_child(editor.apply) : Child{};
            SplitRow::render(bounds);
        }
    };

    bool render_overlay(Rectangle parent, bool enabled) {
        modal.on_escape = cancel.on_click = [this] { request_cancel(); };
        apply.on_click = [this] {
            if (apply_changes()) {
                applied = true;
                modal.close();
            }
        };
        VerticalList form({ .gap = 16.0f, .align = Align::Stretch },
            SplitRow(
                BoldText(draft ? std::format("New {}", Record::noun) : Record::title,
                    { .profile = Profile::TextDisabled, .size = TextSize::Title }),
                BoldText(draft ? "" : record.formatted_number(), { .size = TextSize::Title }),
                { .gap = 8.0f, .align = Align::Center }),
            Divider{},
            fields(),
            Divider{}, Footer(*this));
        modal.render_overlay(parent, form, enabled && !discard.modal.open);
        if (enabled && discard.render_overlay(parent)) modal.close();
        return std::exchange(applied, false);
    }
};

} // namespace demo
