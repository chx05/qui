#pragma once

#include "../qui.hpp"
#include "article_card.hpp"
#include "entity_editor.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace demo {
using namespace qui;

struct ArticleNameBox : TextBox {
    bool is_valid() const override {
        return content.find_first_not_of(" \t\r\n") != std::string::npos;
    }
};

struct Ean13Box : UnitBox {
    text_validator_t available;

    Ean13Box() : UnitBox(Text("EAN-13", { .profile = Profile::TextDisabled, .bold = true }),
        { .max_length = 13 }) {}

    static char check_digit(std::string_view prefix) {
        unsigned sum = 0;
        for (std::size_t i = 0; i < prefix.size(); ++i)
            sum += (prefix[i] - '0') * (i % 2 ? 3 : 1);
        return static_cast<char>('0' + (10 - sum % 10) % 10);
    }

    bool accepts(std::string_view text) const override {
        return text.size() <= 13 && text.find_first_not_of("0123456789") == std::string_view::npos
            && UnitBox::accepts(text);
    }

    bool is_valid() const override {
        return content.size() == 13 && accepts(content)
            && content.back() == check_digit(std::string_view(content).substr(0, 12))
            && (!available || available(content));
    }
};

struct QuantityBox : UnitBox {
    static Text symbol() { return Text("pcs", { .profile = Profile::TextDisabled, .bold = true }); }

    QuantityBox() : UnitBox(symbol()) {}

    bool accepts(std::string_view text) const override {
        return text.find_first_not_of("0123456789") == std::string_view::npos && UnitBox::accepts(text);
    }

    std::optional<unsigned> value() const {
        if (!accepts(content)) return std::nullopt;
        unsigned result = 0;
        const auto end = content.data() + content.size();
        const auto parsed = std::from_chars(content.data(), end, result);
        if (parsed.ec != std::errc{} || parsed.ptr != end) return std::nullopt;
        return result;
    }

    bool is_valid() const override { return value().has_value(); }
};

struct MeasurementBox : UnitBox {
    MeasurementBox(const char* symbol, double initial)
        : UnitBox(Text(symbol, { .profile = Profile::TextDisabled, .bold = true })) {
        // Keep even very small measurements editable without exponent notation.
        char buffer[350];
        const auto text = std::to_chars(buffer, buffer + sizeof(buffer), initial, std::chars_format::fixed);
        if (text.ec == std::errc{}) content.assign(buffer, text.ptr);
    }

    bool accepts(std::string_view text) const override {
        const auto dot = text.find_first_of(".,");
        return text.find_first_not_of("0123456789.,") == std::string_view::npos
            && (dot == std::string_view::npos || text.find_first_of(".,", dot + 1) == std::string_view::npos)
            && UnitBox::accepts(text);
    }

    std::optional<double> value() const {
        if (!accepts(content)) return std::nullopt;
        auto text = content;
        std::replace(text.begin(), text.end(), ',', '.');
        double result = 0;
        const auto end = text.data() + text.size();
        const auto parsed = std::from_chars(text.data(), end, result, std::chars_format::fixed);
        if (parsed.ec != std::errc{} || parsed.ptr != end || result <= 0) return std::nullopt;
        return result;
    }

    bool is_valid() const override { return value().has_value(); }
};

struct LocationCodeBox : TextBox {
    LocationCodeBox() : TextBox({ .hint = "001.001.001", .max_length = 11, .validator = Location::accepts }) {}

    bool is_valid() const override { return Location::valid_code(content); }
};

struct LocationEditor {
    StepModal dialog;
    ScrollView form{ VerticalList{} };
    LocationCodeBox code;
    QuantityBox quantity;
    Location initial;

    void show(Location location = {}) {
        initial = std::move(location);
        form.scroll_y = 0;
        code.clear();
        code.touched = false;
        code.content = initial.code;
        code.options.disabled = !initial.code.empty();
        quantity.clear();
        quantity.touched = false;
        quantity.content = std::to_string(initial.code.empty() ? 1 : initial.free_qty);
        dialog.finish_label = initial.code.empty() ? "Add" : "Apply";
        dialog.show();
    }

    bool valid(const ArticleLocations& locations) const {
        const auto free = quantity.value();
        if (!free || !code.is_valid()) return false;
        if (initial.code.empty()) return *free > 0 && !locations.contains(code.content);
        return code.content == initial.code && *free != initial.free_qty;
    }

    bool render_overlay(Rectangle parent, ArticleLocations& locations, bool enabled) {
        if (!dialog.modal.open) return false;
        const bool adding = initial.code.empty();
        const auto free = quantity.value();
        Text hint("Use three groups like A01.002.003", { .profile = Profile::TextDisabled, .wrap = true });
        if (adding && !dialog.modal.closing && locations.contains(code.content))
            hint = Text("Location already added", { .profile = Profile::Error });
        else if (adding && free == 0) hint = Text("Enter at least 1 pc", { .profile = Profile::Error });
        else if (!adding && !initial.allocated_qty && free == 0)
            hint.content = "This empty location will be removed.";
        else if (!adding) hint.content = free
            ? "Total " + format_pieces(std::uint64_t{*free} + initial.allocated_qty) : "Total -";
        VerticalList body({ .gap = 12.0f, .align = Align::Stretch },
            BoldText(adding ? "Add location" : "Modify location", { .size = TextSize::Title }),
            Divider{},
            EntityEditor<Article>::field(Lucide::map_pin, "Location code", code),
            EntityEditor<Article>::field(Lucide::boxes, "Free", quantity),
            SplitRow(IconedText(Lucide::lock_keyhole, "Allocated", { .profile = Profile::TextDisabled }),
                BoldText(format_pieces(initial.allocated_qty))), hint);
        form.content = make_child(body);
        const ModalStep step{ form, 340.0f, [&] { return valid(locations); } };
        const bool submitted = dialog.render_overlay(parent, std::span{ &step, 1 }, enabled);
        form.content = {};
        if (!submitted) return false;
        if (adding) return locations.add({ code.content, *quantity.value() });
        return locations.set_free(initial.code, *quantity.value());
    }
};

struct LocationCard : Card {
    static SplitRow stock_row(Lucide icon, const char* label, std::uint64_t count) {
        return SplitRow(IconedText(icon, label, { .profile = Profile::TextDisabled }),
            BoldText(format_pieces(count)));
    }

    LocationCard(const Location& location, LocationEditor& editor)
        : Card(VerticalList({ .gap = 8.0f, .align = Align::Stretch },
            SplitRow(BoldText(location.code, { .size = TextSize::SuperRegular }),
                Icon(Lucide::pencil, { .profile = Profile::TextDisabled })),
            stock_row(Lucide::boxes, "Free", location.free_qty),
            stock_row(Lucide::lock_keyhole, "Allocated", location.allocated_qty),
            Divider{}, stock_row(Lucide::sigma, "Total", location.total())),
            { .padding = 14.0f, .on_click = [&editor, location] { editor.show(location); } }) {}
};

struct ArticleEditor : EntityEditor<Article> {
    Ean13Box code;
    ArticleNameBox name;
    MeasurementBox height, width, depth, weight;
    UnitBox free{ QuantityBox::symbol(), { .disabled = true } };
    UnitBox allocated{ QuantityBox::symbol(), { .disabled = true } };
    UnitBox total{ QuantityBox::symbol(), { .disabled = true } };
    ArticleLocations locations;
    // Cards borrow the dialog, whose address must survive moves of the article editor.
    std::unique_ptr<LocationEditor> location_editor = std::make_unique<LocationEditor>();
    ScrollableGrid location_grid{ { .min_column_width = 250.0f, .padding = 10.0f,
        .virtualize_rows = true, .padding_top = field_gap } };
    Button add{ IconedText(Lucide::plus, "Add"), { .width = 80.0f, .profile = Profile::Primary } };
    TabsList compact{ { .initial_tabs = { "Article", "Locations" }, .context_menu = {},
        .closable = false, .addable = false } };
    ScrollView form_scroll{ VerticalList{} };

    explicit ArticleEditor(Article& value, float panel_width = 1020.0f)
        : EntityEditor(value), height("mm", value.height_mm), width("mm", value.width_mm),
        depth("mm", value.depth_mm), weight("gr", value.weight_g), locations(value.locations) {
        modal.width = panel_width;
        modal.scroll.options.scrollable = false;
        name.content = value.name;
        add.on_click = [editor = location_editor.get()] { editor->show(); };
        refresh_locations();
    }

    explicit ArticleEditor(std::unique_ptr<Article> defaults) : ArticleEditor(*defaults) {
        draft = std::move(defaults);
        apply.label = "Import";
        code.content = record.number;
    }

    void refresh_locations() {
        const auto stock = locations.stock();
        free.content = std::to_string(stock.free_qty);
        allocated.content = std::to_string(stock.allocated_qty);
        total.content = std::to_string(stock.total());
        location_grid.clear();
        for (const auto& location : locations) location_grid.add(LocationCard(location, *location_editor));
    }

    bool render_overlay(Rectangle parent, bool enabled) {
        const bool saved = EntityEditor<Article>::render_overlay(parent, enabled && !location_editor->dialog.modal.open);
        if (location_editor->render_overlay(parent, locations, enabled)) {
            refresh_locations();
            if (location_editor->initial.code.empty()) location_grid.scroll.scroll_y = location_grid.scroll.content_h;
        }
        return saved;
    }

    static VerticalList stock_column(Lucide icon, const char* label, UnitBox& box) {
        auto column = field(icon, label, box);
        column.options.expand_x = true;
        return column;
    }

    VerticalList article_fields() {
        VerticalList form({ .gap = 12.0f, .align = Align::Stretch });
        if (draft) form.add(field(Lucide::barcode, "Article code", code));
        form.add(field(Lucide::package, "Article name", name));
        form.add(field(Lucide::move_vertical, "Height", height));
        form.add(field(Lucide::move_horizontal, "Width", width));
        form.add(field(Lucide::move_diagonal, "Depth", depth));
        form.add(field(Lucide::weight, "Weight", weight));
        form.add(HorizontalList({ .gap = 8.0f, .align = Align::Stretch },
            stock_column(Lucide::boxes, "Free", free),
            stock_column(Lucide::lock_keyhole, "Allocated", allocated),
            stock_column(Lucide::sigma, "Total", total)));
        return form;
    }

    struct Columns : Component {
        ArticleEditor& editor;
        VerticalList inputs, items;

        explicit Columns(ArticleEditor& editor)
            : editor(editor), inputs(editor.article_fields()),
            items({ .gap = 0.0f, .align = Align::Stretch },
                HorizontalList({ .gap = 8.0f, .align = Align::Center,
                    .padding_x = editor.location_grid.grid().options.padding },
                    IconedText(Lucide::map_pin, std::format("Locations ({})", editor.locations.size()),
                        { .profile = Profile::TextDisabled }), Spacer::flex(), editor.add),
                editor.location_grid) {}

        bool expands_y() const override { return true; }
        static bool narrow(float width) { return width < 680.0f * g_ctx.dpi_scale; }

        LayoutSize measure(float width, float height) override {
            const float tabs = narrow(width) ? editor.compact.measure(width, height).height + 12.0f * g_ctx.dpi_scale : 0;
            return { width, inputs.measure(width, height).height + tabs };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            if (narrow(bounds.width)) {
                auto& tabs = editor.compact;
                const float h = tabs.measure(bounds.width, bounds.height).height;
                tabs.render({ bounds.x, bounds.y, bounds.width, h });
                bounds.y += h + 12.0f * s;
                bounds.height -= h + 12.0f * s;
                if (tabs.active_tab_title() == "Locations") {
                    items.render(bounds);
                    return;
                }
            }
            else {
                const float input_w = std::min(410.0f * s, bounds.width - 290.0f * s);
                const float offset = input_w + 20.0f * s;
                items.render({ bounds.x + offset, bounds.y, bounds.width - offset, bounds.height });
                bounds.width = input_w;
            }
            if (inputs.measure(bounds.width, bounds.height).height <= bounds.height) inputs.render(bounds);
            else {
                inputs.options.padding_x = 8.0f;
                editor.form_scroll.content = make_child(inputs);
                editor.form_scroll.render(bounds);
                editor.form_scroll.content = {};
            }
        }
    };

    VerticalList fields() override {
        return VerticalList({ .align = Align::Stretch, .expand_y = true }, Columns(*this));
    }

    bool fields_changed() const override {
        return (draft && code.content != record.number) || locations != record.locations
            || name.content != record.name || height.value() != record.height_mm
            || width.value() != record.width_mm || depth.value() != record.depth_mm
            || weight.value() != record.weight_g;
    }

    bool is_valid() const override {
        return (!draft || code.is_valid()) && name.is_valid()
            && height.is_valid() && width.is_valid() && depth.is_valid() && weight.is_valid();
    }

    void save_fields() override {
        if (draft) record.number = code.content;
        record.locations = locations;
        record.name = name.content;
        record.height_mm = *height.value();
        record.width_mm = *width.value();
        record.depth_mm = *depth.value();
        record.weight_g = *weight.value();
    }
};

} // namespace demo
