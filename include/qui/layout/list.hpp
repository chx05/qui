#pragma once

#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/types.hpp"

#include <algorithm>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

namespace qui {

    struct ListOptions {
        float padding = 0.0f;
        float gap = 12.0f;
        Align align = Align::Start;
        bool expand_x = false;
        bool expand_y = false;
        float padding_x = -1.0f; // Overrides padding on the horizontal axis when set.
    };

    struct VerticalList : Component {
        ListOptions options;
        std::vector<Child> children;

        template <typename... Children>
            requires (std::is_base_of_v<Component, std::remove_cvref_t<Children>> && ...)
        explicit VerticalList(ListOptions opts = {}, Children&&... kids)
            : options(std::move(opts)) {
            add_all(std::forward<Children>(kids)...);
        }

        template <typename First, typename... Rest>
            requires std::is_base_of_v<Component, std::remove_cvref_t<First>> &&
        (std::is_base_of_v<Component, std::remove_cvref_t<Rest>> && ...)
            explicit VerticalList(First&& first, Rest&&... rest) {
            add_all(std::forward<First>(first), std::forward<Rest>(rest)...);
        }

        template <typename T>
        void add(T&& kid) {
            children.push_back(make_child(std::forward<T>(kid)));
        }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float pad_x = options.padding_x >= 0.0f ? options.padding_x * s : pad;
            const float gap = options.gap * s;
            const float inner_w = std::max(0.0f, available_w - pad_x * 2.0f);
            const float inner_h = std::max(0.0f, available_h - pad * 2.0f);

            float max_w = 0.0f;
            float total_h = 0.0f;
            size_t count = 0;

            for (const auto& child : children) {
                if (!child) continue;
                const LayoutSize sz = child->measure(inner_w, inner_h);
                max_w = std::max(max_w, sz.width);
                total_h += sz.height;
                ++count;
            }
            if (count > 1) total_h += gap * static_cast<float>(count - 1);

            return { max_w + pad_x * 2.0f, total_h + pad * 2.0f };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float pad_x = options.padding_x >= 0.0f ? options.padding_x * s : pad;
            const float gap = options.gap * s;
            const float inner_x = bounds.x + pad_x;
            const float inner_y = bounds.y + pad;
            const float inner_w = std::max(0.0f, bounds.width - pad_x * 2.0f);
            const float inner_h = std::max(0.0f, bounds.height - pad * 2.0f);

            std::vector<LayoutSize> sizes;
            sizes.reserve(children.size());

            float fixed_h = 0.0f;
            size_t count = 0;
            size_t flex_count = 0;

            for (const auto& child : children) {
                if (!child) {
                    sizes.push_back({});
                    continue;
                }
                const LayoutSize sz = child->measure(inner_w, inner_h);
                sizes.push_back(sz);
                ++count;
                if (child->expands_y()) ++flex_count;
                else fixed_h += sz.height;
            }
            if (count > 1) fixed_h += gap * static_cast<float>(count - 1);
            const float flex_h = (flex_count > 0) ? (std::max(0.0f, inner_h - fixed_h) / static_cast<float>(flex_count)) : 0.0f;

            float y = inner_y;
            for (size_t i = 0; i < children.size(); ++i) {
                if (!children[i]) continue;
                const float ch = children[i]->expands_y() ? flex_h : sizes[i].height;
                const float cw = (children[i]->expands_x() || options.align == Align::Stretch)
                    ? inner_w
                    : std::min(inner_w, sizes[i].width);

                float cx = inner_x;
                if (options.align == Align::Center) cx = inner_x + (inner_w - cw) * 0.5f;
                else if (options.align == Align::End) cx = inner_x + (inner_w - cw);

                children[i]->render({ cx, y, cw, ch });
                y += ch + gap;
            }
        }

    private:
        template <typename... Children>
        void add_all(Children&&... kids) {
            children.reserve(sizeof...(kids));
            (children.push_back(make_child(std::forward<Children>(kids))), ...);
        }
    };

    struct HorizontalList : Component {
        ListOptions options{ .padding = 0.0f, .gap = 10.0f, .align = Align::Center };
        std::vector<Child> children;

        template <typename... Children>
            requires (std::is_base_of_v<Component, std::remove_cvref_t<Children>> && ...)
        explicit HorizontalList(ListOptions opts = { .padding = 0.0f, .gap = 10.0f, .align = Align::Center }, Children&&... kids)
            : options(std::move(opts)) {
            add_all(std::forward<Children>(kids)...);
        }

        template <typename First, typename... Rest>
            requires std::is_base_of_v<Component, std::remove_cvref_t<First>> &&
        (std::is_base_of_v<Component, std::remove_cvref_t<Rest>> && ...)
            explicit HorizontalList(First&& first, Rest&&... rest) {
            add_all(std::forward<First>(first), std::forward<Rest>(rest)...);
        }

        template <typename T>
        void add(T&& kid) {
            children.push_back(make_child(std::forward<T>(kid)));
        }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float pad_x = options.padding_x >= 0.0f ? options.padding_x * s : pad;
            const float gap = options.gap * s;
            const float inner_w = std::max(0.0f, available_w - pad_x * 2.0f);
            const float inner_h = std::max(0.0f, available_h - pad * 2.0f);

            float total_w = 0.0f;
            float max_h = 0.0f;
            size_t count = 0;

            for (const auto& child : children) {
                if (!child) continue;
                const LayoutSize sz = child->measure(inner_w, inner_h);
                total_w += sz.width;
                max_h = std::max(max_h, sz.height);
                ++count;
            }
            if (count > 1) total_w += gap * static_cast<float>(count - 1);

            return { total_w + pad_x * 2.0f, max_h + pad * 2.0f };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float pad_x = options.padding_x >= 0.0f ? options.padding_x * s : pad;
            const float gap = options.gap * s;
            const float inner_x = bounds.x + pad_x;
            const float inner_y = bounds.y + pad;
            const float inner_w = std::max(0.0f, bounds.width - pad_x * 2.0f);
            const float inner_h = std::max(0.0f, bounds.height - pad * 2.0f);

            std::vector<LayoutSize> sizes;
            sizes.reserve(children.size());

            float fixed_w = 0.0f;
            size_t count = 0;
            size_t flex_count = 0;

            for (const auto& child : children) {
                if (!child) {
                    sizes.push_back({});
                    continue;
                }
                const LayoutSize sz = child->measure(inner_w, inner_h);
                sizes.push_back(sz);
                ++count;
                if (child->expands_x()) ++flex_count;
                else fixed_w += sz.width;
            }
            if (count > 1) fixed_w += gap * static_cast<float>(count - 1);
            const float flex_w = (flex_count > 0) ? (std::max(0.0f, inner_w - fixed_w) / static_cast<float>(flex_count)) : 0.0f;

            float x = inner_x;
            for (size_t i = 0; i < children.size(); ++i) {
                if (!children[i]) continue;
                const float cw = children[i]->expands_x() ? flex_w : sizes[i].width;
                const float ch = (children[i]->expands_y() || options.align == Align::Stretch)
                    ? inner_h
                    : std::min(inner_h, sizes[i].height);

                float cy = inner_y;
                if (options.align == Align::Center) cy = inner_y + (inner_h - ch) * 0.5f;
                else if (options.align == Align::End) cy = inner_y + (inner_h - ch);

                children[i]->render({ x, cy, cw, ch });
                x += cw + gap;
            }
        }

    private:
        template <typename... Children>
        void add_all(Children&&... kids) {
            children.reserve(sizeof...(kids));
            (children.push_back(make_child(std::forward<Children>(kids))), ...);
        }
    };

} // namespace qui
