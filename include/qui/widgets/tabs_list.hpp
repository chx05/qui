#pragma once

#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../backend/ui_font.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/id.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "label.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace qui {

    struct TabItemData {
        int tab_id = 0;
        Label label;
        float hover_anim = 0.0f;
        float active_anim = 0.0f;
        float close_hover_anim = 0.0f;
    };

    struct TabsOptions {
        std::vector<Label> initial_tabs = { "Dashboard" };
        std::vector<Label> available_tabs = { "Dashboard", "Customers", "Services", "Documents", "Invoices" };
        bool closable = true;
        bool addable = true;
        bool animate_dropdown = true;
        std::optional<Shadow> shadow;
        tab_select_callback_t on_select;
    };

    struct TabsList : Component {
        TabsOptions options;
        tab_select_callback_t on_select;

        std::vector<TabItemData> tabs;
        int active_tab_id = -1;
        int next_tab_id = 1;

        bool scroll_to_end = false;
        float scroll_x = 0.0f;
        float content_w = 0.0f;
        bool dragging_bar = false;
        float drag_offset = 0.0f;

        float plus_hover = 0.0f;
        Rectangle plus_btn_rect = {};

        bool dropdown_open = false;
        bool dropdown_closing = false;
        int dropdown_opened_frame = -1;
        float dropdown_progress = 0.0f;
        float dropdown_t = 0.0f;
        Vector2 dropdown_anchor = {};
        std::vector<float> dropdown_hovers;

        explicit TabsList(TabsOptions opts = {})
            : options(std::move(opts)) {
            on_select = std::move(options.on_select);
            options.on_select = {};
            for (const auto& tab_label : options.initial_tabs) {
                tabs.push_back(TabItemData{ next_tab_id++, tab_label });
            }
            if (!tabs.empty()) active_tab_id = tabs.front().tab_id;
            dropdown_hovers.assign(options.available_tabs.size(), 0.0f);
        }

        bool expands_x() const override { return true; }

        const std::string& active_tab_title() const {
            static const std::string empty;
            for (const auto& tab : tabs) {
                if (tab.tab_id == active_tab_id) return tab.label.text();
            }
            return empty;
        }

        void add_tab(Label tab_label, bool select = true) {
            tabs.push_back(TabItemData{ next_tab_id++, std::move(tab_label) });
            if (select) {
                active_tab_id = tabs.back().tab_id;
                scroll_to_end = true;
                if (on_select) on_select(tabs.back().label.text());
            }
        }

        LayoutSize measure(float available_w, float /*available_h*/) override {
            const float s = g_ctx.dpi_scale;
            return { std::max(60.0f * s, available_w), 32.0f * s };
        }

        void render(Rectangle bounds) override {
            const float s = g_ctx.dpi_scale;
            const float dt = std::min(GetFrameTime(), 0.05f);

            if (is_rect_hovered(bounds)) {
                const float wheel = GetMouseWheelMove();
                if (wheel != 0.0f) scroll_x -= wheel * 40.0f;
            }

            float max_scroll = std::max(0.0f, content_w - bounds.width);
            scroll_x = std::clamp(scroll_x, 0.0f, max_scroll);

            float cursor_x = bounds.x - scroll_x;
            const float tab_h = 28.0f * s;
            const float tab_gap = 4.0f * s;
            const float tab_y = bounds.y;

            float font_size = 16.0f;
            const detail::UiFont* f = current_font(&font_size);

            bool selection_changed = false;
            std::string selected_title;

            detail::push_scissor(bounds);

            for (size_t i = 0; i < tabs.size(); ++i) {
                if (i > 0) cursor_x += tab_gap;

                TabItemData& tab = tabs[i];
                const bool selected = (tab.tab_id == active_tab_id);
                const bool can_close = options.closable && (tabs.size() > 1);

                tab.active_anim += ((selected ? 1.0f : 0.0f) - tab.active_anim) * std::clamp(dt * 14.0f, 0.0f, 1.0f);

                const LayoutSize lbl_sz = tab.label.measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
                const float close_btn_w = can_close ? (18.0f * s) : 0.0f;
                const float pad_x = 12.0f * s;
                const float w = lbl_sz.width + pad_x * 2.0f + close_btn_w;
                const Rectangle r = { cursor_x, tab_y, w, tab_h };
                cursor_x += w;

                const bool in_tab_rect = is_rect_hovered(r);
                const Vector2 close_center = { r.x + r.width - pad_x * 0.5f - 6.0f * s, r.y + tab_h * 0.5f };
                const float close_radius = 7.0f * s;
                bool in_close_circle = false;
                if (can_close && in_tab_rect) {
                    const Vector2 m = GetMousePosition();
                    const float dx = m.x - close_center.x;
                    const float dy = m.y - close_center.y;
                    const float hit_r = close_radius + 3.0f * s;
                    in_close_circle = (dx * dx + dy * dy <= hit_r * hit_r);
                }

                const widget_id_t tab_wid = hash_id_with_seed("TabItem", id ^ static_cast<widget_id_t>(tab.tab_id * 2654435761u));
                const widget_id_t close_wid = hash_id_with_seed("TabClose", id ^ static_cast<widget_id_t>(tab.tab_id * 2654435761u));

                bool close_hovered = false;
                bool close_held = false;
                const bool close_clicked = can_close && item_behavior(close_wid, in_close_circle, &close_hovered, &close_held);

                bool tab_hovered = false;
                bool tab_held = false;
                bool clicked = item_behavior(tab_wid, in_tab_rect && !in_close_circle, &tab_hovered, &tab_held);

                tab.hover_anim += (((tab_hovered || close_hovered) ? 1.0f : 0.0f) - tab.hover_anim) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
                if (can_close) {
                    tab.close_hover_anim += ((close_hovered ? 1.0f : 0.0f) - tab.close_hover_anim) * std::clamp(dt * 14.0f, 0.0f, 1.0f);
                    if (close_clicked) clicked = false;
                }

                const Rgba bg_col = Rgba::lerp(
                    Rgba::lerp(g_style.color(ColorSlot::TabBgInactive), g_style.color(ColorSlot::TabBgHover), tab.hover_anim),
                    g_style.color(ColorSlot::TabBgActive),
                    tab.active_anim
                );

                const Shadow& tab_sh = options.shadow ? *options.shadow : g_style.tab_shadow;
                detail::draw_sdf_rect(
                    r, 7.0f * s, apply_content_alpha(bg_col.to_color()),
                    (tab.active_anim > 0.01f) ? (1.0f * s) : 0.0f,
                    apply_content_alpha(Rgba::from_float(1.0f, 1.0f, 1.0f, 0.08f * tab.active_anim).to_color()),
                    (tab.active_anim > 0.01f) ? (tab_sh.spread * s) : 0.0f,
                    { tab_sh.offset.x * s, tab_sh.offset.y * s },
                    apply_content_alpha(tab_sh.effective_color(tab.active_anim).to_color())
                );

                const Rgba text_col = Rgba::lerp(
                    g_style.color(ColorSlot::TabTextInactive),
                    g_style.color(ColorSlot::TabTextActive),
                    std::max(tab.hover_anim, tab.active_anim)
                );
                const Rectangle lbl_rect = {
                    r.x + pad_x,
                    r.y + (tab_h - lbl_sz.height) * 0.5f,
                    lbl_sz.width,
                    lbl_sz.height
                };
                tab.label.render(lbl_rect, &text_col, 1.0f, TextSize::Regular, false);

                if (can_close) {
                    if (tab.close_hover_anim > 0.01f) {
                        detail::draw_sdf_rect(
                            { close_center.x - close_radius, close_center.y - close_radius, close_radius * 2.0f, close_radius * 2.0f },
                            close_radius,
                            apply_content_alpha(Rgba::from_float(1.0f, 1.0f, 1.0f, tab.close_hover_anim * 0.15f).to_color())
                        );
                    }
                    const float cr = 3.5f * s;
                    const Color x_col = apply_content_alpha(
                        Rgba::lerp(g_style.color(ColorSlot::TabTextInactive), g_style.color(ColorSlot::TabTextActive), tab.close_hover_anim).to_color());
                    detail::draw_sdf_line({ close_center.x - cr, close_center.y - cr },
                        { close_center.x + cr, close_center.y + cr }, 1.4f * s, x_col);
                    detail::draw_sdf_line({ close_center.x + cr, close_center.y - cr },
                        { close_center.x - cr, close_center.y + cr }, 1.4f * s, x_col);
                }

                if (clicked) {
                    if (active_tab_id != tab.tab_id) {
                        active_tab_id = tab.tab_id;
                        selection_changed = true;
                        selected_title = tab.label.text();
                    }
                }
                else if (close_clicked) {
                    const bool closing_active = (active_tab_id == tab.tab_id);
                    if (closing_active) {
                        if (i + 1 < tabs.size()) active_tab_id = tabs[i + 1].tab_id;
                        else if (i > 0) active_tab_id = tabs[i - 1].tab_id;
                    }
                    tabs.erase(tabs.begin() + static_cast<ptrdiff_t>(i));
                    if (closing_active) {
                        selection_changed = true;
                        selected_title = active_tab_title();
                    }
                    break;
                }
            }

            if (options.addable) {
                if (!tabs.empty()) cursor_x += tab_gap;
                const float size = 28.0f * s;
                const Rectangle r = { cursor_x, tab_y, size, size };
                cursor_x += size;

                const widget_id_t plus_id = hash_id_with_seed("TabPlus", id);
                bool hovered = false;
                bool held = false;
                const bool clicked = item_behavior(plus_id, is_rect_hovered(r), &hovered, &held);

                plus_hover += ((hovered ? 1.0f : 0.0f) - plus_hover) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
                const Rgba bg_col = Rgba::lerp(
                    g_style.color(ColorSlot::TabBgHover).with_alpha(0.30f),
                    g_style.color(ColorSlot::TabBgHover).with_alpha(0.95f),
                    plus_hover
                );
                detail::draw_sdf_rect(r, 7.0f * s, apply_content_alpha(bg_col.to_color()));

                const Vector2 center = { r.x + size * 0.5f, r.y + size * 0.5f };
                const float arm = 4.5f * s;
                const Color plus_col = apply_content_alpha(
                    Rgba::lerp(g_style.color(ColorSlot::TabTextInactive), g_style.color(ColorSlot::TabTextActive), plus_hover).to_color());
                detail::draw_sdf_line({ center.x - arm, center.y }, { center.x + arm, center.y }, 1.5f * s, plus_col);
                detail::draw_sdf_line({ center.x, center.y - arm }, { center.x, center.y + arm }, 1.5f * s, plus_col);

                if (clicked) {
                    open_dropdown(r, s);
                }
            }

            detail::pop_scissor();

            content_w = std::max(0.0f, cursor_x - (bounds.x - scroll_x));
            max_scroll = std::max(0.0f, content_w - bounds.width);
            if (scroll_to_end) {
                scroll_x = max_scroll;
                scroll_to_end = false;
            }
            scroll_x = std::clamp(scroll_x, 0.0f, max_scroll);

            if (max_scroll > 1.0f) {
                const float bar_h = g_style.scrollbar_size;
                const float track_w = bounds.width;
                const float thumb_w = std::max(24.0f, track_w * (bounds.width / content_w));
                const float thumb_x = bounds.x + (track_w - thumb_w) * (scroll_x / max_scroll);
                const Rectangle thumb_rect = { thumb_x, bounds.y + bounds.height - bar_h, thumb_w, bar_h };

                const widget_id_t bar_id = hash_id_with_seed("TabHScrollBar", id);
                const bool bar_allow_hover = (g_ctx.active_item_id == 0 && (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
                    || (g_ctx.active_item_id == bar_id);
                const bool thumb_hovered = bar_allow_hover && is_rect_hovered({ thumb_rect.x, thumb_rect.y - 4.0f, thumb_rect.width, thumb_rect.height + 6.0f });
                if (thumb_hovered && g_ctx.active_item_id == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    dragging_bar = true;
                    drag_offset = GetMousePosition().x - thumb_x;
                    g_ctx.active_item_id = bar_id;
                }
                if (dragging_bar) {
                    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                        const float new_thumb_x = std::clamp(GetMousePosition().x - drag_offset, bounds.x, bounds.x + track_w - thumb_w);
                        scroll_x = ((new_thumb_x - bounds.x) / std::max(1.0f, track_w - thumb_w)) * max_scroll;
                    }
                    else {
                        dragging_bar = false;
                    }
                }
                mark_item_interaction(thumb_hovered, dragging_bar);

                const Rgba grab_col = dragging_bar
                    ? g_style.color(ColorSlot::ScrollbarGrabActive)
                    : (thumb_hovered ? g_style.color(ColorSlot::ScrollbarGrabHovered) : g_style.color(ColorSlot::ScrollbarGrab));
                detail::draw_sdf_rect(thumb_rect, bar_h * 0.5f, apply_content_alpha(grab_col.to_color()));
            }

            if (render_dropdown(bounds, s, dt, selected_title)) {
                selection_changed = true;
            }

            if (selection_changed && on_select) {
                on_select(selected_title);
            }
        }

    private:
        void open_dropdown(Rectangle trigger_rect, float s);
        void close_dropdown();
        bool render_dropdown(Rectangle bar_bounds, float s, float dt, std::string& out_selected_title);
    };

} // namespace qui

#include "detail/tab_dropdown.inl"
