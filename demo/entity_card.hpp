#pragma once

#include "../qui.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demo {
using namespace qui;

inline std::string quote_field(std::string_view value) {
    std::string out;
    out.reserve(value.size() + 2);
    out.push_back('"');
    for (char ch : value) {
        switch (ch) {
        case '\\': out += "\\\\"; break;
        case '"':  out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:   out.push_back(ch); break;
        }
    }
    out.push_back('"');
    return out;
}

inline std::string quoted_row(std::initializer_list<std::string_view> fields) {
    std::string out;
    for (auto field : fields) {
        if (!out.empty()) out.push_back(',');
        out += quote_field(field);
    }
    return out;
}

inline std::string format_code(const std::string& number) {
    return number.starts_with('#') ? number : "#" + number;
}

inline std::string format_pieces(std::uint64_t pieces) {
    return std::format("{} {}", pieces, pieces == 1 ? "pc" : "pcs");
}

inline std::string format_datetime(std::chrono::sys_seconds value) {
    static const DateTimeFormat format;
    return format.format(value);
}

struct StatusOption {
    const char* label;
    Profile profile;
    const char* action = nullptr;
    bool confirm = false;

    std::string action_label(bool multi) const {
        if (action) return std::string(action) + (multi ? " all" : "");
        return std::string(multi ? "Mark all as " : "Mark as ") + label;
    }
};

template <typename Record>
concept HasStatus = requires(const Record& record) {
    record.status;
    Record::statuses;
    record.status_info();
    record.next_status();
};

// Use the same definitions in the Copy folder and when dispatching its selection.
template <typename Record>
struct CopyField {
    Lucide icon;
    const char* label;
    const char* key;
    std::string (*read)(const Record&);
    const char* unit = nullptr;
};

template <typename Record>
struct EntityMenu {
    ContextMenu menu;
    Record* target = nullptr;
    std::vector<Record*> targets;

    static Lucide status_icon(StatusOption option) {
        return option.profile == Profile::Success ? Lucide::circle_check : Lucide::circle_minus;
    }

    static std::string join_codes(const std::vector<Record*>& records) {
        std::string text;
        for (const Record* record : records) {
            if (!text.empty()) text.push_back(',');
            text += record->number;
        }
        return text;
    }

    void show(Record& record) {
        target = &record;
        targets.clear();
        ContextMenuEntries copy;
        copy.add(IconedText(Lucide::hash, "Code"), "number");
        for (const auto& field : Record::copy_fields())
            copy.add(IconedText(field.icon, field.label), field.key);
        copy.add(IconedText(Lucide::clipboard_list, "All"), "all");

        menu = ContextMenu{
            ContextMenuFolder(IconedText(Lucide::copy, "Copy"), std::move(copy)),
            ContextMenuSeparator{}
        };
        if constexpr (HasStatus<Record>) {
            const auto next = Record::statuses[static_cast<std::size_t>(record.next_status())];
            menu.add(IconedText(status_icon(next), next.action_label(false)), "status");
        }
        menu.add(IconedText(Lucide::pencil, "Modify"), "modify");
        menu.add(ContextMenuSeparator{});
        menu.add(IconedText(Lucide::trash_2, "Delete", { .profile = Profile::Error }), "delete");
        menu.open_at(GetMousePosition());
    }

    void show_multi(std::vector<Record*> records) {
        target = nullptr;
        targets = std::move(records);
        menu = ContextMenu::for_selection(targets.size());
        menu.add(IconedText(Lucide::copy, "Copy"), "copy");
        menu.add(ContextMenuSeparator{});
        if constexpr (HasStatus<Record>) {
            for (std::size_t i = std::size(Record::statuses); i-- > 0; ) {
                const auto option = Record::statuses[i];
                menu.add(IconedText(status_icon(option), option.action_label(true)), "status:" + std::to_string(i));
            }
            menu.add(ContextMenuSeparator{});
        }
        menu.add(IconedText(Lucide::trash_2, "Delete", { .profile = Profile::Error }), "delete");
        menu.open_at(GetMousePosition());
    }

    static void copy(const Record& record, std::string_view key) {
        if (key == "number") SetClipboardText(record.number.c_str());
        else if (key == "all") SetClipboardText(record.to_quoted_row().c_str());
        else {
            for (const auto& field : Record::copy_fields()) {
                if (key == field.key) {
                    SetClipboardText(field.read(record).c_str());
                    return;
                }
            }
        }
    }
};

template <typename Record>
struct EntityCardOptions {
    EntityMenu<Record>* context_menu = nullptr;
};

template <typename Record>
struct EntityCard : Card {
    Record& record;
    EntityCardOptions<Record> card_options;

    explicit EntityCard(Record& value, EntityCardOptions<Record> opts = {})
        : record(value), card_options(opts) {
        if constexpr (HasStatus<Record>) options.accent_profile = record.status_info().profile;
    }

    void on_hover() override {
        Card::on_hover();
        draw_border = Rgba::lerp(draw_border, draw_accent, hover_anim);
    }

    void render(Rectangle bounds) override {
        if constexpr (HasStatus<Record>) options.accent_profile = record.status_info().profile;
        Card::render(bounds);
    }

    void on_right_click() override {
        if (!selection && card_options.context_menu) card_options.context_menu->show(record);
    }

    LayoutSize measure_content(float available_w, float available_h) override {
        return with_layout([&](VerticalList& body) { return body.measure(available_w, available_h); });
    }

    void render_content(Rectangle inner) override {
        with_layout([&](VerticalList& body) { body.render(inner); });
    }

    static IconedText detail_row(Lucide icon, const std::string& value) {
        return IconedText(icon, value.empty() ? "-" : value,
            { .profile = Profile::TextDisabled, .size = TextSize::Regular, .wrap = true });
    }

    virtual VerticalList details() const = 0;
    virtual Child footer() const = 0;

    template <typename Fn>
    decltype(auto) with_layout(Fn&& fn) const {
        Text number(record.formatted_number(), { .size = TextSize::SuperRegular, .bold = true });
        auto fields = details();
        auto summary = footer();
        Divider divider;
        auto layout = [&](Component& heading) -> decltype(auto) {
            VerticalList body({ .gap = 12.0f, .align = Align::Stretch },
                heading, fields, Spacer::flex(), divider, *summary);
            return fn(body);
        };
        if constexpr (HasStatus<Record>) {
            const auto status = record.status_info();
            Badge badge(status.label, { .profile = status.profile, .dot = true });
            SplitRow header(number, badge);
            return layout(header);
        }
        else return layout(number);
    }
};

} // namespace demo
