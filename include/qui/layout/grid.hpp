#pragma once

#include "../backend/scissor.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <vector>

namespace qui {

    struct GridOptions {
        int columns = 0; // 0 = responsive auto-fit using min_column_width
        float min_column_width = 260.0f;
        float gap_x = 16.0f;
        float gap_y = 16.0f;
        float padding = 0.0f;
        bool expand_x = true;
        bool expand_y = false;
        bool equal_row_height = true;
        // For stable content only. Offscreen rows do not receive render/input calls.
        // Call invalidate_layout() after edits that change item sizes or order.
        bool virtualize_rows = false;
        float overscan = 32.0f; // logical units for shadows and hover effects
    };

    struct Grid : Component {
        GridOptions options;
        std::vector<Child> children;

        template <typename... Children>
            requires (std::is_base_of_v<Component, std::remove_cvref_t<Children>> && ...)
        explicit Grid(GridOptions opts = {}, Children&&... kids)
            : options(std::move(opts)) {
            children.reserve(sizeof...(kids));
            (children.push_back(make_child(std::forward<Children>(kids))), ...);
        }

        template <typename T>
        void add(T&& kid) {
            children.push_back(make_child(std::forward<T>(kid)));
            invalidate_layout();
        }

        void clear() {
            children.clear();
            invalidate_layout();
        }

        void invalidate_layout() { valid_ = false; }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float /*available_h*/) override {
            layout(available_w);
            return { options.expand_x ? available_w : inner_w_ + 2.0f * pad_, height_ };
        }

        void render(Rectangle bounds) override {
            layout(bounds.width);
            const float top = bounds.y + pad_;
            auto first = rows_.begin();
            float limit = FLT_MAX;
            if (options.virtualize_rows && options.gap_y >= 0.0f) {
                if (const auto clip = detail::current_scissor()) {
                    if (clip->height <= 0.0f || clip->width <= 0.0f) return;
                    const float margin = std::max(0.0f, options.overscan) * scale_;
                    const float start = clip->y - top - margin;
                    limit = clip->y + clip->height - top + margin;
                    first = std::lower_bound(first, rows_.end(), start,
                        [](const Row& row, float y) { return row.y + row.height < y; });
                }
            }

            for (auto it = first; it != rows_.end() && it->y <= limit; ++it) {
                const Row& row = *it;
                for (size_t j = row.begin; j < row.end; ++j) {
                    const auto& cell = cells_[j];
                    const float x = bounds.x + pad_ + float(j - row.begin) * (col_w_ + gap_x_);
                    const float h = options.equal_row_height ? row.height : cell.height;
                    auto& child = children[cell.index];
                    if (child) child->render({ x, top + row.y, col_w_, h });
                }
            }
        }

    private:
        struct Cell { size_t index; float height; };
        struct Row { size_t begin, end; float y, height; };
        std::vector<Cell> cells_;
        std::vector<Row> rows_;
        bool valid_ = false;
        size_t count_ = 0;
        int cols_ = 0;
        float inner_w_ = 0, col_w_ = 0, height_ = 0, scale_ = 0, pad_ = 0, gap_x_ = 0, gap_y_ = 0;

        void layout(float width) {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float gx = options.gap_x * s;
            const float gy = options.gap_y * s;
            const float inner = std::max(1.0f, width - 2.0f * pad);
            const int cols = resolve_columns(inner, gx, s);
            if (options.virtualize_rows && valid_ && count_ == children.size() &&
                scale_ == s && inner_w_ == inner && pad_ == pad &&
                gap_x_ == gx && gap_y_ == gy && cols_ == cols) return;

            valid_ = false;
            count_ = children.size();
            scale_ = s;
            inner_w_ = inner;
            pad_ = pad;
            gap_x_ = gx;
            gap_y_ = gy;
            cols_ = cols;
            col_w_ = std::max(1.0f, (inner - gx * float(cols - 1)) / float(cols));
            cells_.clear();
            rows_.clear();
            cells_.reserve(count_);
            float y = 0.0f;
            for (size_t i = 0; i < count_; ++i) {
                if (!children[i]) continue;
                if (cells_.size() % size_t(cols) == 0) {
                    if (!rows_.empty()) y += rows_.back().height + gy;
                    rows_.push_back({ cells_.size(), cells_.size(), y, 0.0f });
                }
                const float h = children[i]->measure(col_w_, FLT_MAX).height;
                cells_.push_back({ i, h });
                Row& row = rows_.back();
                row.end = cells_.size();
                row.height = std::max(row.height, h);
            }
            height_ = 2.0f * pad + (rows_.empty() ? 0.0f : y + rows_.back().height);
            valid_ = options.virtualize_rows;
        }

        int resolve_columns(float inner_w, float gap_x, float s) const {
            if (options.columns > 0) return options.columns;
            const float min_w = std::max(40.0f * s, options.min_column_width * s);
            return std::max(1, static_cast<int>(floorf((inner_w + gap_x) / (min_w + gap_x))));
        }
    };

} // namespace qui
