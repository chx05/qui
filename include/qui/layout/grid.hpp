#pragma once

#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/id.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../widgets/card.hpp"
#include "../widgets/text.hpp"
#include "aligned.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <type_traits>
#include <unordered_set>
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
        bool selectable = false; // Left click selects one Card (or deselects if already selected); Ctrl+click toggles; Shift+drag box-toggles and blocks child mouse events.
    };

    struct Grid : Component {
        GridOptions options;
        std::vector<Child> children;
        CardSelection selection;
        bool box_selecting = false;
        Vector2 box_start = {};
        Vector2 box_end = {};
        std::unordered_set<widget_id_t> box_base_ids;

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
            clear_selection();
            children.clear();
            invalidate_layout();
        }

        template <typename Predicate>
        size_t erase_if(Predicate remove) {
            const auto count = std::erase_if(children, [&](const Child& child) {
                if (!remove(child)) return false;
                if (child) {
                    selection.ids.erase(child->id);
                    box_base_ids.erase(child->id);
                    if (selection.right_clicked == child->id) selection.right_clicked = 0;
                }
                return true;
            });
            if (count) invalidate_layout();
            return count;
        }

        void clear_selection() {
            selection = {};
            box_selecting = false;
            box_base_ids.clear();
            box_start = {};
            box_end = {};
        }

        Rectangle selection_box() const {
            return {
                std::min(box_start.x, box_end.x),
                std::min(box_start.y, box_end.y),
                std::abs(box_end.x - box_start.x),
                std::abs(box_end.y - box_start.y)
            };
        }

        size_t selected_count() const { return options.selectable ? selection.ids.size() : 0; }
        bool is_selected(const Card& card) const {
            return options.selectable && selection.ids.contains(card.id);
        }

        // Grid order, including selected cards outside the visible rows.
        std::vector<Card*> selected_cards() const {
            std::vector<Card*> result;
            if (!selected_count()) return result;
            result.reserve(selected_count());
            for (const auto& child : children) {
                if (!child || !selection.ids.contains(child->id)) continue;
                if (auto* card = dynamic_cast<Card*>(child.get())) result.push_back(card);
            }
            return result;
        }

        // Consume a right click after rendering, before changing the children.
        std::vector<Card*> take_context_cards() {
            const auto target = std::exchange(selection.right_clicked, 0);
            if (!target || !options.selectable) return {};
            if (selected_count() > 1) return selected_cards();
            for (const auto& child : children) {
                if (!child || child->id != target) continue;
                if (auto* card = dynamic_cast<Card*>(child.get())) return { card };
            }
            return {};
        }

        static Text empty_text() {
            return Text("Empty", { .profile = Profile::TextDisabled, .bold = true });
        }

        void invalidate_layout() { valid_ = false; }

        bool expands_x() const override { return options.expand_x; }
        bool expands_y() const override { return options.expand_y; }

        LayoutSize measure(float available_w, float /*available_h*/) override {
            layout(available_w);
            return { options.expand_x ? available_w : inner_w_ + 2.0f * pad_, height_ };
        }

        void render(Rectangle bounds) override {
            selection.right_clicked = 0;
            if (!options.selectable && (!selection.ids.empty() || box_selecting)) clear_selection();
            layout(bounds.width);

            const bool shift_down = options.selectable &&
                (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
            const widget_id_t box_id = hash_id_with_seed("SelectionBox", id);
            if (box_selecting && (!options.selectable || g_ctx.active_item_id != box_id)) {
                box_selecting = false;
                box_base_ids.clear();
            }

            const auto clip = detail::current_scissor();
            const bool empty_clip = options.virtualize_rows && options.gap_y >= 0.0f &&
                clip && (clip->height <= 0.0f || clip->width <= 0.0f);
            const bool can_interact = !is_input_blocked() && !g_ctx.dragging_window;
            const Rectangle visible = clip ? detail::intersect_rect(bounds, *clip) : bounds;
            const bool in_bounds = is_rect_hovered(bounds);

            if (empty_clip || rows_.empty()) {
                if (box_selecting && !can_interact) {
                    selection.ids = std::move(box_base_ids);
                    box_base_ids.clear();
                    box_selecting = false;
                }
                else if (box_selecting && (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) || !IsMouseButtonDown(MOUSE_BUTTON_LEFT))) {
                    box_selecting = false;
                    box_base_ids.clear();
                }
                if (!empty_clip) {
                    Text label = empty_text();
                    Aligned({ .align = Align::Center, .align_y = Align::Center, .expand_x = true, .expand_y = true },
                        label).render(bounds);
                }
                return;
            }

            if (options.selectable && shift_down && can_interact && !box_selecting &&
                g_ctx.active_item_id == 0 && in_bounds && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                const Vector2 m = GetMousePosition();
                box_selecting = true;
                box_start = { m.x - bounds.x, m.y - bounds.y };
                box_end = box_start;
                box_base_ids = selection.ids;
                g_ctx.active_item_id = box_id;
            }

            Rectangle draw_box{};
            bool finish_box = false;
            if (box_selecting) {
                if (!can_interact) {
                    selection.ids = std::move(box_base_ids);
                    box_base_ids.clear();
                    box_selecting = false;
                }
                else {
                    const Vector2 m = GetMousePosition();
                    const float cx = visible.width > 0.0f ? std::clamp(m.x, visible.x, visible.x + visible.width) : m.x;
                    const float cy = visible.height > 0.0f ? std::clamp(m.y, visible.y, visible.y + visible.height) : m.y;
                    box_end = { cx - bounds.x, cy - bounds.y };
                    const Rectangle local_box = selection_box();
                    apply_box_selection(local_box);
                    draw_box = { bounds.x + local_box.x, bounds.y + local_box.y, local_box.width, local_box.height };
                    finish_box = IsMouseButtonReleased(MOUSE_BUTTON_LEFT) || !IsMouseButtonDown(MOUSE_BUTTON_LEFT);
                }
            }

            const float top = bounds.y + pad_;
            auto first = rows_.begin();
            float limit = FLT_MAX;
            if (options.virtualize_rows && options.gap_y >= 0.0f && clip) {
                const float margin = std::max(0.0f, options.overscan) * scale_;
                const float start = clip->y - top - margin;
                limit = clip->y + clip->height - top + margin;
                first = std::lower_bound(first, rows_.end(), start,
                    [](const Row& row, float y) { return row.y + row.height < y; });
            }

            const bool block_children = options.selectable && (shift_down || box_selecting);
            bool background = !block_children && selected_count() && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
                g_ctx.active_item_id == id) && in_bounds;
            const Vector2 mouse = background ? GetMousePosition() : Vector2{};

            {
                struct RestoreInputBlock {
                    bool active;
                    bool prev_popup;
                    bool prev_bypass;
                    explicit RestoreInputBlock(bool block)
                        : active(block),
                        prev_popup(block ? std::exchange(g_ctx.popup_active_last_frame, true) : false),
                        prev_bypass(block ? std::exchange(g_ctx.bypass_popup_block, false) : false) {
                    }
                    ~RestoreInputBlock() {
                        if (!active) return;
                        g_ctx.popup_active_last_frame = prev_popup;
                        g_ctx.bypass_popup_block = prev_bypass;
                    }
                } block_guard(block_children);

                for (auto it = first; it != rows_.end() && it->y <= limit; ++it) {
                    const Row& row = *it;
                    for (size_t j = row.begin; j < row.end; ++j) {
                        const auto& cell = cells_[j];
                        const float x = bounds.x + pad_ + float(j - row.begin) * (col_w_ + gap_x_);
                        const float h = options.equal_row_height ? row.height : cell.height;
                        auto& child = children[cell.index];
                        if (!child) continue;
                        const Rectangle rect{ x, top + row.y, col_w_, h };
                        if (background && CheckCollisionPointRec(mouse, rect)) background = false;
                        auto* card = options.selectable ? dynamic_cast<Card*>(child.get()) : nullptr;
                        if (card) card->render_selectable(rect, selection);
                        else child->render(rect);
                    }
                }
            }

            if (options.selectable && (box_selecting || (shift_down && in_bounds))) {
                mark_item_interaction(in_bounds, box_selecting);
            }
            if (box_selecting) {
                if (!finish_box && (draw_box.width > 0.0f || draw_box.height > 0.0f)) {
                    const float s = g_ctx.dpi_scale;
                    const Rectangle visual{
                        draw_box.x,
                        draw_box.y,
                        std::max(draw_box.width, 1.0f * s),
                        std::max(draw_box.height, 1.0f * s)
                    };
                    const Rgba accent = g_style.color(ColorSlot::TextDisabled);
                    const Rgba bg = accent.with_alpha(0.16f);
                    const Rgba border = accent.with_alpha(0.42f);
                    const float r = std::min(4.0f * s, std::min(visual.width, visual.height) * 0.5f);
                    detail::draw_sdf_rect(visual, r, apply_content_alpha(bg.to_color()),
                        1.0f * s, apply_content_alpha(border.to_color()));
                }
                if (finish_box) {
                    box_selecting = false;
                    box_base_ids.clear();
                }
            }
            else if (background && item_behavior(id, true, nullptr, nullptr)) {
                clear_selection();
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

        static bool intersects_selection_box(Rectangle box, Rectangle rect) {
            const bool ox = box.width > 0.0f
                ? (box.x < rect.x + rect.width && box.x + box.width > rect.x)
                : (box.x >= rect.x && box.x < rect.x + rect.width);
            const bool oy = box.height > 0.0f
                ? (box.y < rect.y + rect.height && box.y + box.height > rect.y)
                : (box.y >= rect.y && box.y < rect.y + rect.height);
            return ox && oy;
        }

        void apply_box_selection(Rectangle local_box) {
            selection.ids = box_base_ids;
            const float box_bottom = local_box.y + local_box.height;
            for (const Row& row : rows_) {
                const float row_y = pad_ + row.y;
                if (options.gap_y >= 0.0f && row_y > box_bottom) break;
                if (row_y + row.height < local_box.y) continue;
                for (size_t j = row.begin; j < row.end; ++j) {
                    const auto& cell = cells_[j];
                    auto& child = children[cell.index];
                    if (!child || !dynamic_cast<Card*>(child.get())) continue;
                    const float x = pad_ + float(j - row.begin) * (col_w_ + gap_x_);
                    const float h = options.equal_row_height ? row.height : cell.height;
                    if (intersects_selection_box(local_box, { x, row_y, col_w_, h })) {
                        selection.toggle(child->id);
                    }
                }
            }
        }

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
            if (rows_.empty()) {
                const float empty_h = empty_text().measure(inner, FLT_MAX).height;
                height_ = std::max(2.0f * pad, empty_h);
                valid_ = options.virtualize_rows && empty_h > 0.0f;
            }
            else {
                height_ = 2.0f * pad + y + rows_.back().height;
                valid_ = options.virtualize_rows;
            }
        }

        int resolve_columns(float inner_w, float gap_x, float s) const {
            if (options.columns > 0) return options.columns;
            const float min_w = std::max(40.0f * s, options.min_column_width * s);
            return std::max(1, static_cast<int>(floorf((inner_w + gap_x) / (min_w + gap_x))));
        }
    };

} // namespace qui
