#pragma once

#include "../backend/api.hpp"
#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/id.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "../backend/dpi.hpp"
#include "context_menu_entry.hpp"
#include "text.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace qui {

    struct ContextMenu : Component, ContextMenuEntries {
        using ContextMenuEntries::ContextMenuEntries;

        // Pass the number of targets, then append the actions for this selection.
        static ContextMenu for_selection(std::size_t count) {
            if (count <= 1) return {};
            return {
                ContextMenuHeading(Text("Multi selection", { .profile = Profile::TextDisabled }),
                    Text(std::to_string(count), { .profile = Profile::TextDisabled })),
                ContextMenuSeparator{}
            };
        }

        bool animated = true;
        float max_height = 0.0f; // Logical pixels including padding. Zero uses the whole viewport.
        std::optional<std::size_t> marked_index; // Right-aligned dot on a top-level item.

        bool is_open() const { return phase != Phase::Closed; }

        void open_at(Vector2 point) {
            if (empty()) return;
            anchor = point;
            above_y = point.y;
            place_above.reset();
            phase = Phase::Opening;
            progress = 1.0f - std::cbrt(1.0f - opacity);
            opened_frame = g_ctx.frame_index;
            folders.clear();
            reveal_folder.reset();
            scroll_y = 0.0f;
            hovered_row.reset();
            selection.reset();
            g_ctx.popup_active_this_frame = true;
            g_ctx.focused_input_id = 0;
        }

        void open_below(Rectangle trigger) {
            const float gap = 4.0f * g_ctx.dpi_scale;
            open_at({ trigger.x, trigger.y + trigger.height + gap });
            above_y = trigger.y - gap;
        }

        void close() {
            if (!is_open() || phase == Phase::Closing) return;
            if (!animated || opacity == 0.0f) {
                phase = Phase::Closed;
                opacity = 0.0f;
                return;
            }
            phase = Phase::Closing;
            progress = std::sqrt(1.0f - opacity);
        }

        // Consume once after render(), including the frame that starts the closing animation.
        std::optional<ContextMenuSelection> take_selection() {
            return std::exchange(selection, std::nullopt);
        }

        LayoutSize measure(float available_w, float available_h) override {
            if (empty()) return {};
            return layout(available_w, available_h).size;
        }

        // Overlays may use the entire window, even if the trigger is inside a narrow layout.
        void render() {
            if (!is_open()) return;
            Rectangle bounds = g_ctx.overlay_bounds;
            if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
                bounds = { 0, 0, static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight()) };
            }
            render(bounds);
        }

        void render(Rectangle bounds) override {
            if (!is_open()) return;
            advance(std::clamp(GetFrameTime(), 0.0f, 1.0f / 30.0f));
            if (!is_open() || bounds.width <= 0.0f || bounds.height <= 0.0f) return;

            auto view = place(bounds);
            std::shared_ptr<const ContextMenuEntry> command;
            if (phase != Phase::Closing) {
                g_ctx.popup_active_this_frame = true;
                if (auto clicked = handle_input(view)) {
                    const Row& row = view.rows[*clicked];
                    if (row.entry->children()) {
                        toggle_folder(row.key);
                        if (!animated) view = place(bounds);
                    }
                    else if (row.entry->on_click) {
                        command = row.entry;
                        close();
                    }
                    else {
                        selection = row.entry->activate();
                        if (selection) close();
                    }
                }
            }

            // Keep the frame alive if a command replaces the menu before the overlay pass.
            if (is_open() && opacity >= 0.001f) {
                g_ctx.deferred_overlays.push_back([view = std::move(view), hovered = hovered_row, alpha = opacity]() {
                    draw(view, hovered, alpha);
                });
            }
            if (command) command->on_click();
        }

    private:
        enum class Phase { Closed, Opening, Open, Closing };
        struct FolderState {
            bool expanded = false;
            float t = 0.0f;
        };

        // Local coordinates before scrolling, animation and viewport scaling.
        struct Row {
            std::shared_ptr<const ContextMenuEntry> entry;
            widget_id_t key;
            float x, y, height;
            bool last;
            float expansion = 0.0f;
            float branch_end = 0.0f;
            float branch_clip = std::numeric_limits<float>::max();
            float branch_x = 0.0f;
            float branch_y = 0.0f;
            float clip_end = std::numeric_limits<float>::max();
        };

        struct View {
            std::vector<Row> rows;
            std::optional<widget_id_t> marked_row;
            LayoutSize size = {};
            float content_height = 0.0f;
            float scale = 1.0f;
            float scroll = 0.0f, limit = 0.0f;
            Rectangle panel = {}, clip = {}, thumb = {};
            bool thumb_hovered = false, dragging = false;

            float screen_y(float y) const { return clip.y + (y - scroll) * scale; }

            Rectangle rect(const Row& row) const {
                const float indent = row.x * scale;
                return { clip.x + indent, screen_y(row.y), std::max(0.0f, clip.width - indent), row.height * scale };
            }

            float visible_bottom(const Row& row) const {
                return std::min(clip.y + clip.height, screen_y(row.clip_end));
            }
        };

        std::optional<ContextMenuSelection> selection;
        std::optional<widget_id_t> hovered_row, reveal_folder;
        std::unordered_map<widget_id_t, FolderState> folders;
        float scroll_y = 0.0f, drag_offset = 0.0f;
        Vector2 anchor = {};
        float above_y = 0.0f;
        std::optional<bool> place_above;
        int opened_frame = -1;
        Phase phase = Phase::Closed;
        float progress = 0.0f;
        float opacity = 0.0f;

        void toggle_folder(widget_id_t key) {
            auto& state = folders[key];
            state.expanded = !state.expanded;
            if (state.expanded) reveal_folder = key;
            else reveal_folder.reset();
            if (!animated) state.t = state.expanded ? 1.0f : 0.0f;
        }

        void advance(float dt) {
            const float step = animated ? dt / 0.16f : 1.0f;
            for (auto& [key, state] : folders) {
                state.t = std::clamp(state.t + (state.expanded ? step : -step), 0.0f, 1.0f);
            }
            if (phase == Phase::Open) return;
            const bool closing = phase == Phase::Closing;
            const float duration = closing ? 0.12f : 0.16f;
            progress = animated ? std::min(1.0f, progress + dt / duration) : 1.0f;
            const float inv = 1.0f - progress;
            opacity = closing ? 1.0f - progress * progress : 1.0f - inv * inv * inv;
            if (progress >= 1.0f) phase = closing ? Phase::Closed : Phase::Open;
        }

        // Each occurrence has a stable path, including when a subtree is reused in two folders.
        float append_rows(View& view, const ContextMenuEntries& group, float x,
            std::optional<std::size_t> parent = std::nullopt) const {
            const float s = g_ctx.dpi_scale;
            const widget_id_t seed = hash_id_with_seed("ContextMenuItem", parent ? view.rows[*parent].key : 0);
            float width = parent ? 0.0f : 145.0f * s;
            float widest = 0.0f;
            float trailing = parent || marked_index ? 1.0f : 0.0f;
            for (std::size_t i = 0; i < group.entries.size(); ++i) {
                const auto& entry = group.entries[i];
                const auto* children = entry->children();
                const auto size = entry->measure();
                const auto key = seed + static_cast<widget_id_t>(i);
                if (!parent && marked_index == i && !children) view.marked_row = key;
                const std::size_t index = view.rows.size();
                if (index != 0) view.content_height += 3.0f * s;
                const bool last = i + 1 == group.entries.size();
                const float center_y = view.content_height + size.height * 0.5f;
                const float parent_x = parent ? view.rows[*parent].x : 0.0f;
                if (parent && last) view.rows[*parent].branch_end = center_y;
                view.rows.push_back({ entry, key, x, view.content_height, size.height, last });
                if (parent) {
                    view.rows.back().branch_x = parent_x;
                    if (last) view.rows.back().branch_y = center_y;
                }
                view.content_height += size.height;
                widest = std::max(widest, x + size.width);
                width = std::max(width, x + size.width + (children ? 18.0f * s : 0.0f));

                if (!children || children->empty()) continue;
                const auto it = folders.find(key);
                if (it == folders.end() || it->second.t <= 0.0f) continue;
                const float t = it->second.t;
                const float amount = t * t * (3.0f - 2.0f * t);
                trailing = std::max(trailing, amount);
                const float start = view.content_height;
                const float child_width = append_rows(view, *children, x + indent_step * s, index);
                width = std::lerp(width, std::max(width, child_width), amount);
                view.content_height = std::lerp(start, view.content_height, amount);
                Row& folder = view.rows[index];
                folder.expansion = amount;
                if (amount < 1.0f) {
                    folder.branch_clip = std::min(folder.branch_clip, view.content_height);
                    for (std::size_t j = index + 1; j < view.rows.size(); ++j) {
                        auto& limit = view.rows[j].clip_end;
                        limit = std::min(limit, view.content_height);
                    }
                }
            }
            // Share one column for arrows or the selection dot, even across nested folders.
            return std::max(width, widest + 20.0f * s * trailing);
        }

        static constexpr float indent_step = 26.0f;

        View layout(float available_w, float available_h) const {
            View view;
            view.rows.reserve(entries.size());
            const float s = g_ctx.dpi_scale;
            const float pad = 6.0f * s;
            float width = append_rows(view, *this, 0.0f) + pad * 2.0f;
            const float height = view.content_height + pad * 2.0f;
            float cap = available_h > 0.0f ? available_h : height;
            if (max_height > 0.0f) cap = std::min(cap, max_height * s);
            // Only shrink when even the entire viewport cannot accommodate the natural width.
            const auto fit = [&](float w) {
                const float fit_w = available_w > 0.0f ? std::min(1.0f, available_w / w) : 1.0f;
                return std::min(fit_w, cap / std::min(height, 40.0f * s));
            };
            if (height * fit(width) > cap) width += 9.0f * s;
            view.scale = fit(width);
            view.size = { width * view.scale, std::min(cap, height * view.scale) };
            view.limit = std::max(0.0f, height - cap / view.scale);
            return view;
        }

        View place(Rectangle bounds) {
            View view = layout(bounds.width, bounds.height);
            const float w = view.size.width, h = view.size.height;
            if (!place_above.has_value()) place_above = anchor.y + h > bounds.y + bounds.height && above_y - h >= bounds.y;
            const float y = *place_above ? above_y - h : anchor.y;
            const float zoom = 0.80f + 0.20f * opacity;
            view.panel = {
                std::clamp(anchor.x, bounds.x, bounds.x + std::max(0.0f, bounds.width - w)),
                std::clamp(y, bounds.y, bounds.y + std::max(0.0f, bounds.height - h)),
                w * zoom, h * zoom
            };
            view.scale *= zoom;
            const float s = g_ctx.dpi_scale * view.scale;
            const float pad = 6.0f * s;
            const float gutter = view.limit > 0.0f ? 9.0f * s : 0.0f;
            view.clip = { view.panel.x + pad, view.panel.y + pad,
                view.panel.width - 2.0f * pad - gutter, std::max(0.0f, view.panel.height - 2.0f * pad) };

            // Keep the first child reachable when opening a folder at the foot of the menu.
            if (reveal_folder) {
                for (std::size_t i = 0; i + 1 < view.rows.size(); ++i) {
                    const Row& parent = view.rows[i];
                    if (parent.key != *reveal_folder || parent.expansion <= 0.0f) continue;
                    const Row& child = view.rows[i + 1];
                    const float end = std::min(child.y + child.height, child.clip_end);
                    scroll_y = std::max(scroll_y, std::min(parent.y, end - view.clip.height / view.scale));
                    if (parent.expansion >= 1.0f) reveal_folder.reset();
                    break;
                }
            }
            view.scroll = scroll_y = std::clamp(scroll_y, 0.0f, view.limit);
            if (view.limit > 0.0f) {
                const float track = view.clip.height;
                const float thumb_h = std::min(track, std::max(20.0f * s, track * track / (view.content_height * view.scale)));
                view.thumb = { view.clip.x + view.clip.width + 6.0f * s,
                    view.clip.y + (track - thumb_h) * (scroll_y / view.limit),
                    g_style.scrollbar_size * view.scale, thumb_h };
            }
            return view;
        }

        void handle_scroll(View& view, Vector2 mouse) {
            if (view.limit <= 0.0f) return;
            const float s = g_ctx.dpi_scale * view.scale;
            const widget_id_t bar = hash_id_with_seed("ContextMenuScroll", id);
            const float travel = view.clip.height - view.thumb.height;
            if (CheckCollisionPointRec(mouse, view.panel)) {
                const float wheel = GetMouseWheelMove();
                if (wheel != 0.0f) {
                    reveal_folder.reset();
                    scroll_y -= wheel * 36.0f * g_ctx.dpi_scale;
                }
            }

            const Rectangle hit = { view.thumb.x - 5.0f * s, view.thumb.y, view.thumb.width + 10.0f * s, view.thumb.height };
            view.thumb_hovered = CheckCollisionPointRec(mouse, hit);
            if (view.thumb_hovered && !g_ctx.active_item_id && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                g_ctx.active_item_id = bar;
                drag_offset = mouse.y - view.thumb.y;
                reveal_folder.reset();
            }
            view.dragging = g_ctx.active_item_id == bar;
            if (view.dragging && travel > 0.0f) {
                scroll_y = (mouse.y - view.clip.y - drag_offset) / travel * view.limit;
            }
            mark_item_interaction(view.thumb_hovered, view.dragging);
            view.scroll = scroll_y = std::clamp(scroll_y, 0.0f, view.limit);
            view.thumb.y = view.clip.y + travel * (scroll_y / view.limit);
        }

        std::optional<std::size_t> handle_input(View& view) {
            if (opened_frame == g_ctx.frame_index) return std::nullopt;
            const Vector2 mouse = GetMousePosition();
            const bool outside = !CheckCollisionPointRec(mouse, view.panel);
            if (IsKeyPressed(KEY_ESCAPE) || (outside &&
                (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)))) {
                close();
                return std::nullopt;
            }

            hovered_row.reset();
            handle_scroll(view, mouse);
            if (view.dragging || !CheckCollisionPointRec(mouse, view.clip)) return std::nullopt;
            for (std::size_t i = 0; i < view.rows.size(); ++i) {
                const Row& row = view.rows[i];
                if (!CheckCollisionPointRec(mouse, view.rect(row)) || mouse.y >= view.visible_bottom(row) ||
                    !row.entry->interactive()) continue;
                bool hovered = false;
                const bool previous = std::exchange(g_ctx.bypass_popup_block, true);
                const bool clicked = item_behavior(hash_id_with_seed("MenuRow", id) ^ row.key, true, &hovered, nullptr);
                g_ctx.bypass_popup_block = previous;
                if (hovered) hovered_row = row.key;
                if (clicked) return i;
                break;
            }
            return std::nullopt;
        }

        static Rectangle intersect(Rectangle a, Rectangle b) {
            const float x0 = std::max(a.x, b.x);
            const float y0 = std::max(a.y, b.y);
            const float x1 = std::min(a.x + a.width, b.x + b.width);
            const float y1 = std::min(a.y + a.height, b.y + b.height);
            return { x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0) };
        }

        static void draw_tree(const View& view, const Row& row, Rectangle r, float alpha) {
            const float s = g_ctx.dpi_scale * view.scale;
            const float fb = detail::get_fb_scale();
            const Color line = g_style.color(ColorSlot::TextDisabled).with_alpha(0.32f * alpha).to_color();
            const float inset = 14.0f * s;
            const float t = std::max(1.0f, std::round(1.2f * s * fb)) / fb;
            const float ht = t * 0.5f;
            const float rad = std::max(2.0f / fb, std::round(4.0f * s * fb) / fb);
            const float outer_r = rad + t;
            const Rectangle clip = {
                view.clip.x, view.clip.y, view.clip.width,
                std::max(0.0f, view.visible_bottom(row) - view.clip.y)
            };

            if (row.expansion > 0.0f) {
                const float stem_x0 = std::round((view.clip.x + row.x * view.scale + inset - ht) * fb) / fb;
                const float branch_y0 = std::round((view.screen_y(row.branch_end) - ht) * fb) / fb;
                const float y_join = branch_y0 + t - outer_r;
                const float start = std::max(clip.y, r.y + r.height + s);
                const float limit_y = row.branch_clip < std::numeric_limits<float>::max()
                    ? std::min(clip.y + clip.height, view.screen_y(row.branch_clip))
                    : clip.y + clip.height;
                const float end = std::min(limit_y, y_join);
                if (end > start) {
                    const Rectangle stem_clip = intersect(clip, { stem_x0 - 1.0f, start, t + 2.0f, end - start });
                    if (stem_clip.width > 0.0f && stem_clip.height > 0.0f) {
                        detail::push_scissor(stem_clip);
                        detail::draw_sdf_rect({ stem_x0, start, t, (end - start) + 2.0f * s }, 0.0f, line);
                        detail::pop_scissor();
                    }
                }
            }

            if (row.x == 0.0f) return;
            const float x0 = std::round((view.clip.x + row.branch_x * view.scale + inset - ht) * fb) / fb;
            const float cy = row.last ? view.screen_y(row.branch_y) : (r.y + r.height * 0.5f);
            const float y0 = std::round((cy - ht) * fb) / fb;
            const float end_x = std::round((r.x - 2.0f * s) * fb) / fb;
            if (!row.last) {
                if (end_x > x0 + t) detail::draw_sdf_rect({ x0 + t, y0, end_x - (x0 + t), t }, 0.0f, line);
                return;
            }
            if (end_x <= x0) return;
            const float y1 = y0 + t;
            const float y_join = y1 - outer_r;
            const float elbow_w = std::max(2.0f * outer_r, (end_x - x0) + 2.0f * outer_r);
            const Rectangle elbow_clip = intersect(clip, { x0 - 1.0f, y_join, (end_x - x0) + 1.0f, (y1 - y_join) + 1.0f });
            if (elbow_clip.width > 0.0f && elbow_clip.height > 0.0f) {
                detail::push_scissor(elbow_clip);
                detail::draw_sdf_rect({ x0, y1 - 2.0f * outer_r, elbow_w, 2.0f * outer_r },
                    outer_r, BLANK, t, line);
                detail::pop_scissor();
            }
        }

        static void draw_chevron(Rectangle r, float amount, float alpha, float s) {
            const float angle = amount * 1.57079633f;
            const float dx = std::cos(angle) * s, dy = std::sin(angle) * s;
            const float x = r.x + r.width - 14.0f * s, y = r.y + r.height * 0.5f;
            const Color color = g_style.color(ColorSlot::Text).with_alpha(alpha * 0.78f).to_color();
            const Vector2 tip = { x + 1.75f * dx, y + 1.75f * dy };
            for (float side : { -3.5f, 3.5f }) {
                detail::draw_sdf_line({ x - 1.75f * dx - side * dy, y - 1.75f * dy + side * dx },
                    tip, 1.5f * s, color);
            }
        }

        static void draw(const View& view, std::optional<widget_id_t> hovered, float alpha) {
            const float s = g_ctx.dpi_scale * view.scale;
            const Shadow& shadow = g_style.dropdown_shadow;
            detail::draw_sdf_rect(view.panel, 10.0f * s,
                g_style.color(ColorSlot::PopupBg).with_alpha(alpha).to_color(),
                g_style.popup_border_size, g_style.color(ColorSlot::Border).with_alpha(alpha).to_color(),
                shadow.spread * s, { shadow.offset.x * s, shadow.offset.y * s },
                shadow.effective_color(alpha).to_color());

            detail::push_scissor(view.clip);
            for (const auto& row : view.rows) {
                const Rectangle r = view.rect(row);
                const float bottom = view.visible_bottom(row);
                if (r.y >= bottom || bottom <= view.clip.y) continue;
                if (r.y + r.height <= view.clip.y && row.expansion == 0.0f) continue;
                const bool partial = bottom < r.y + r.height && bottom < view.clip.y + view.clip.height;
                if (partial) detail::push_scissor({ view.clip.x, view.clip.y, view.clip.width, bottom - view.clip.y });
                draw_tree(view, row, r, alpha);
                if (r.y + r.height > view.clip.y) {
                    const bool hot = hovered == row.key;
                    row.entry->draw(r, hot, alpha, view.scale);
                    if (row.entry->children()) draw_chevron(r, row.expansion, alpha, s);
                    else if (view.marked_row == row.key) {
                        if (const auto* item = dynamic_cast<const ContextMenuItem*>(row.entry.get())) {
                            const float radius = 3.0f * s;
                            const float x = r.x + r.width - 14.0f * s;
                            const float y = r.y + r.height * 0.5f;
                            detail::draw_sdf_rect({ x - radius, y - radius, radius * 2, radius * 2 }, radius,
                                apply_content_alpha(item->text_color(hot).with_alpha(alpha).to_color()));
                        }
                    }
                }
                if (partial) detail::pop_scissor();
            }
            detail::pop_scissor();

            if (view.limit > 0.0f) {
                const auto slot = view.dragging ? ColorSlot::ScrollbarGrabActive :
                    (view.thumb_hovered ? ColorSlot::ScrollbarGrabHovered : ColorSlot::ScrollbarGrab);
                detail::draw_sdf_rect(view.thumb, view.thumb.width * 0.5f, g_style.color(slot).with_alpha(alpha).to_color());
            }
        }
    };

} // namespace qui
