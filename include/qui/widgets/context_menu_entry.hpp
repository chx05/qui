#pragma once

#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "label.hpp"

#include <algorithm>
#include <concepts>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace qui {

    struct ContextMenuSelection {
        Label label;
        std::string key;
    };

    struct ContextMenuEntries;

    struct ContextMenuEntry {
        // A command closes the menu and runs instead of returning a selection.
        callback_t on_click;

        virtual ~ContextMenuEntry() = default;
        virtual LayoutSize measure() const = 0;
        virtual void draw(Rectangle bounds, bool hovered, float alpha, float scale) const = 0;
        virtual bool interactive() const { return true; }
        virtual const ContextMenuEntries* children() const { return nullptr; }
        virtual std::optional<ContextMenuSelection> activate() const { return std::nullopt; }
    };

    struct ContextMenuItem : ContextMenuEntry {
        static constexpr float padding_x = 10.0f;
        ContextMenuSelection value;

        explicit ContextMenuItem(Label label, std::string key = {})
            : value{ std::move(label), std::move(key) } {}

        ContextMenuItem(Label label, callback_t action) : ContextMenuItem(std::move(label)) {
            on_click = std::move(action);
        }

        LayoutSize measure() const override {
            const float s = g_ctx.dpi_scale;
            const LayoutSize size = value.label.measure();
            return { size.width + 2.0f * padding_x * s, std::max(28.0f * s, size.height + 8.0f * s) };
        }

        Rgba text_color(bool hovered) const {
            return value.label.has_default_profile()
                ? g_style.color(ColorSlot::Text).with_alpha(hovered ? 1.0f : 0.70f)
                : value.label.resolved_color();
        }

        void draw(Rectangle bounds, bool hovered, float alpha, float scale) const override {
            const float s = g_ctx.dpi_scale * scale;
            if (hovered) {
                const auto bg = value.label.has_default_profile() ? ColorSlot::Button : ColorSlot::FrameBgActive;
                detail::draw_sdf_rect(bounds, 6.0f * s, g_style.color(bg).with_alpha(alpha).to_color());
            }
            const Rgba color = text_color(hovered);
            const float height = value.label.measure().height * scale;
            const Rectangle label_rect = {
                bounds.x + padding_x * s, bounds.y + (bounds.height - height) * 0.5f,
                std::max(0.0f, bounds.width - 2.0f * padding_x * s), height
            };
            value.label.render(label_rect, &color, alpha, TextSize::Regular, false, scale);
        }

        std::optional<ContextMenuSelection> activate() const override { return value; }
    };

    struct ContextMenuHeading : ContextMenuItem {
        std::optional<Label> trailing;

        explicit ContextMenuHeading(Label label, std::optional<Label> right = {})
            : ContextMenuItem(std::move(label)), trailing(std::move(right)) {}

        LayoutSize measure() const override {
            auto size = ContextMenuItem::measure();
            if (trailing) {
                const auto right = trailing->measure();
                size.width += 12.0f * g_ctx.dpi_scale + right.width;
                size.height = std::max(size.height, right.height + 8.0f * g_ctx.dpi_scale);
            }
            return size;
        }

        void draw(Rectangle bounds, bool, float alpha, float scale) const override {
            ContextMenuItem::draw(bounds, false, alpha, scale);
            if (!trailing) return;
            const auto size = trailing->measure();
            const float width = size.width * scale, height = size.height * scale;
            trailing->render({ bounds.x + bounds.width - padding_x * g_ctx.dpi_scale * scale - width,
                bounds.y + (bounds.height - height) * 0.5f, width, height },
                nullptr, alpha, TextSize::Regular, false, scale);
        }

        bool interactive() const override { return false; }
        std::optional<ContextMenuSelection> activate() const override { return std::nullopt; }
    };

    struct ContextMenuSeparator : ContextMenuEntry {
        bool interactive() const override { return false; }

        LayoutSize measure() const override { return { 0.0f, 7.0f * g_ctx.dpi_scale }; }

        void draw(Rectangle bounds, bool, float alpha, float scale) const override {
            const float s = g_ctx.dpi_scale * scale;
            const float y = bounds.y + bounds.height * 0.5f;
            detail::draw_sdf_line({ bounds.x + 6.0f * s, y }, { bounds.x + bounds.width - 6.0f * s, y },
                s, g_style.color(ColorSlot::Border).with_alpha(alpha).to_color());
        }
    };

    // Both the root menu and each folder accept the same mix of labels and custom entries.
    struct ContextMenuEntries {
        ContextMenuEntries() = default;

        template <typename... Items>
            requires (sizeof...(Items) > 0 &&
                ((std::convertible_to<Items, Label> || std::derived_from<Items, ContextMenuEntry>) && ...))
        ContextMenuEntries(Items... items) {
            entries.reserve(sizeof...(items));
            (add(std::move(items)), ...);
        }

        void add(Label label, std::string key = {}) {
            add(ContextMenuItem(std::move(label), std::move(key)));
        }

        template <std::derived_from<ContextMenuEntry> Entry>
        void add(Entry entry) {
            entries.push_back(std::make_shared<Entry>(std::move(entry)));
        }

        bool empty() const { return entries.empty(); }

        std::vector<std::shared_ptr<const ContextMenuEntry>> entries;
    };

    struct ContextMenuFolder : ContextMenuItem {
        ContextMenuEntries items;

        ContextMenuFolder(Label label, ContextMenuEntries contents = {})
            : ContextMenuItem(std::move(label)), items(std::move(contents)) {}

        const ContextMenuEntries* children() const override { return &items; }
        bool interactive() const override { return !items.empty(); }
        std::optional<ContextMenuSelection> activate() const override { return std::nullopt; }
    };

} // namespace qui
