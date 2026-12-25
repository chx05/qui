#pragma once

#include "../backend/frame.hpp"
#include "../backend/shapes.hpp"
#include "../backend/window.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/input.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "../widgets/notice_modal.hpp"
#include "../widgets/text.hpp"
#include "traffic_lights.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace qui {

    struct WindowOptions {
        WindowMode mode = WindowMode::Panel;
        float width = 320.0f;
        float padding = 24.0f;
        float topbar_height = 0.0f;
        float topbar_gap = -1.0f;
        bool show_traffic_lights = true;
    };

    struct Window : Component {
        WindowOptions options;
        Child topbar;
        Child body;
        TrafficLights traffic_lights;
        float cached_card_h = 0.0f;

        template <typename TopT, typename BodyT>
        Window(WindowOptions opts, TopT&& top, BodyT&& content)
            : options(std::move(opts)),
            topbar(make_child(std::forward<TopT>(top))),
            body(make_child(std::forward<BodyT>(content))) {
        }

        template <typename BodyT>
        Window(WindowOptions opts, BodyT&& content)
            : options(std::move(opts)),
            body(make_child(std::forward<BodyT>(content))) {
        }

        LayoutSize measure(float available_w, float available_h) override {
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const float inner_w = (options.mode == WindowMode::Card)
                ? std::max(1.0f, options.width * s - pad * 2.0f)
                : std::max(1.0f, available_w - pad * 2.0f);
            const float topbar_h = measure_topbar_height(inner_w, s);
            const float topbar_gap = resolve_topbar_gap(s);
            const bool has_topbar = static_cast<bool>(topbar) || options.show_traffic_lights;
            const bool explicit_topbar = (options.topbar_height > 0.0f);
            const float header_top = explicit_topbar ? 0.0f : pad;
            const LayoutSize body_sz = body ? body->measure(inner_w, available_h) : LayoutSize{};
            const float total_w = (options.mode == WindowMode::Card) ? (options.width * s) : available_w;
            const float header_bottom = has_topbar ? (header_top + topbar_h + topbar_gap) : pad;
            const float total_h = header_bottom + body_sz.height + pad;
            return { total_w, std::max(100.0f * s, total_h) };
        }

        void render(Rectangle bounds) override {
            suppress_drag_this_frame = false;
            const float s = g_ctx.dpi_scale;
            const float pad = options.padding * s;
            const bool maximized = (options.mode == WindowMode::Panel) && detail::is_app_maximized();

            const float inner_x = bounds.x + pad;
            const float inner_y = bounds.y + pad;
            const float inner_w = std::max(1.0f, bounds.width - pad * 2.0f);

            const float topbar_h = measure_topbar_height(inner_w, s);
            const float topbar_gap = resolve_topbar_gap(s);
            const bool has_topbar = static_cast<bool>(topbar) || options.show_traffic_lights;
            const bool explicit_topbar = (options.topbar_height > 0.0f);
            const float topbar_top = explicit_topbar ? bounds.y : inner_y;

            if (has_topbar) {
                const Rectangle header_bounds = compute_header_bounds(bounds, s);
                const float lights_gap = 16.0f * s;
                const LayoutSize lights_sz = options.show_traffic_lights ? traffic_lights.measure() : LayoutSize{};
                const float top_avail_w = std::max(0.0f, inner_w - (options.show_traffic_lights ? (lights_sz.width + lights_gap) : 0.0f));

                if (topbar) {
                    const LayoutSize top_sz = topbar->measure(top_avail_w, topbar_h);
                    const float cw = topbar->expands_x() ? top_avail_w : std::min(top_avail_w, top_sz.width);
                    const float ch = std::min(topbar_h, top_sz.height);
                    const float cy = explicit_topbar
                        ? std::min(inner_y, topbar_top + std::max(0.0f, topbar_h - ch))
                        : (topbar_top + (topbar_h - ch) * 0.5f);
                    topbar->render({ inner_x, cy, cw, ch });
                }

                if (options.show_traffic_lights) {
                    const Rectangle lights_rect = {
                        inner_x + inner_w - lights_sz.width,
                        topbar_top + (topbar_h - lights_sz.height) * 0.5f,
                        lights_sz.width,
                        lights_sz.height
                    };
                    const TrafficLightAction action = traffic_lights.render(lights_rect);
                    if (has_action(action, TrafficLightAction::Close) && on_close_requested) on_close_requested();
                    if (has_action(action, TrafficLightAction::Minimize)) detail::minimize_app_window();
                    if (options.mode == WindowMode::Panel && has_action(action, TrafficLightAction::Maximize)) {
                        if (maximized) detail::restore_app_window();
                        else detail::maximize_app_window();
                    }
                }

                if (options.mode == WindowMode::Panel &&
                    !is_input_blocked() && !g_ctx.any_item_hovered && !g_ctx.any_item_active &&
                    CheckCollisionPointRec(GetMousePosition(), header_bounds) &&
                    IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                {
                    const double now = GetTime();
                    if (now - g_ctx.last_header_click_time <= 0.35) {
                        g_ctx.last_header_click_time = -10.0;
                        g_ctx.dragging_window = false;
                        suppress_drag_this_frame = true;
                        if (maximized) detail::restore_app_window();
                        else detail::maximize_app_window();
                    }
                    else {
                        g_ctx.last_header_click_time = now;
                    }
                }
            }

            if (body) {
                const float body_y = has_topbar ? (topbar_top + topbar_h + topbar_gap) : inner_y;
                const float body_h = std::max(0.0f, (bounds.y + bounds.height - pad) - body_y);
                body->render({ inner_x, body_y, inner_w, body_h });
            }
        }

        void render_frame(float pop_alpha, float pop_scale, float content_alpha,
            NoticeModal* modal, callback_t close_cb) {
            on_close_requested = std::move(close_cb);

            begin_frame();
            g_ctx.content_alpha = content_alpha;

            const float s = g_ctx.dpi_scale;
            const bool is_card = (options.mode == WindowMode::Card);
            const bool maximized = !is_card && detail::is_app_maximized();
            const float shadow_pad = maximized ? 0.0f : (38.0f * s);

            Rectangle win_rect = {};
            if (is_card) {
                const LayoutSize card_sz = measure(options.width * s, 0.0f);
                win_rect = { shadow_pad, shadow_pad, card_sz.width, card_sz.height };
            }
            else {
                win_rect = {
                    shadow_pad,
                    shadow_pad,
                    std::max(100.0f, static_cast<float>(GetScreenWidth()) - shadow_pad * 2.0f),
                    std::max(100.0f, static_cast<float>(GetScreenHeight()) - shadow_pad * 2.0f)
                };
            }

            const Vector2 center = { win_rect.x + win_rect.width * 0.5f, win_rect.y + win_rect.height * 0.5f };

            if (maximized) push_style_var(StyleVar::WindowRounding, 0.0f);

            const bool using_pop_pass = (pop_alpha < 0.999f || fabsf(pop_scale - 1.0f) > 0.001f);
            detail::begin_ui_frame(win_rect);

            const Shadow& win_sh = g_style.window_shadow;
            detail::draw_sdf_rect(
                win_rect,
                g_style.window_rounding,
                g_style.color(ColorSlot::WindowBg).to_color(),
                g_style.window_border_size,
                g_style.color(ColorSlot::Border).to_color(),
                maximized ? 0.0f : (win_sh.spread * s),
                { maximized ? 0.0f : (win_sh.offset.x * s), maximized ? 0.0f : (win_sh.offset.y * s) },
                win_sh.effective_color().to_color(),
                maximized ? BLANK : Color{ 255, 255, 255, 24 }
            );

            g_ctx.overlay_bounds = win_rect;
            render(win_rect);

#ifndef NDEBUG
            render_debug_fps(win_rect, s);
#endif

            handle_input_tab_navigation();
            const Rectangle drag_bounds = is_card ? win_rect : compute_header_bounds(win_rect, s);
            const bool maximized_now = !is_card && detail::is_app_maximized();
            handle_window_drag(drag_bounds, maximized || maximized_now || suppress_drag_this_frame);
            suppress_drag_this_frame = false;

            if (modal) modal->render_overlay(win_rect);

            if (is_card) {
                if (fabsf(win_rect.height - cached_card_h) > 1.0f) {
                    cached_card_h = win_rect.height;
                    const int target_w = static_cast<int>(roundf(win_rect.width + shadow_pad * 2.0f));
                    const int target_h = static_cast<int>(roundf(win_rect.height + shadow_pad * 2.0f));
                    if (!detail::is_app_maximized()) {
                        detail::set_app_window_size(target_w, target_h);
                    }
                }
            }

            for (auto& draw_fn : g_ctx.deferred_overlays) draw_fn();
            g_ctx.deferred_overlays.clear();

            if (using_pop_pass) detail::end_pop_pass(center, pop_alpha, pop_scale);
            detail::end_ui_frame();

            if (maximized) pop_style_var();
            g_ctx.content_alpha = 1.0f;
            end_frame();
            on_close_requested = {};
        }

    private:
        callback_t on_close_requested;
        bool suppress_drag_this_frame = false;
#ifndef NDEBUG
        FpsText fps_text{ { .profile = Profile::TextDisabled } };

        void render_debug_fps(Rectangle win_rect, float s) {
            constexpr float fps_scale = 0.75f;
            fps_text.update_text();
            const LayoutSize sz = fps_text.measure_styled(win_rect.width, win_rect.height, TextSize::Regular, false, fps_scale);
            const float pad = options.padding * s;
            const float margin_x = std::max(10.0f * s, pad);
            const float margin_y = std::max(4.0f * s, (pad - sz.height) * 0.5f);
            fps_text.render_styled(
                { win_rect.x + win_rect.width - margin_x - sz.width,
                  win_rect.y + win_rect.height - margin_y - sz.height,
                  sz.width, sz.height },
                nullptr, 0.75f, TextSize::Regular, false, fps_scale);
        }
#endif

        float resolve_topbar_gap(float s) const {
            if (options.topbar_gap >= 0.0f) return options.topbar_gap * s;
            return (options.mode == WindowMode::Card ? 20.0f : 12.0f) * s;
        }

        float measure_topbar_height(float inner_w, float s) const {
            if (options.topbar_height > 0.0f) return options.topbar_height * s;
            float h = options.show_traffic_lights ? traffic_lights.measure().height : 0.0f;
            if (topbar) {
                const float lights_w = options.show_traffic_lights ? (traffic_lights.measure().width + 16.0f * s) : 0.0f;
                h = std::max(h, topbar->measure(std::max(0.0f, inner_w - lights_w), 100.0f * s).height);
            }
            return h;
        }

        Rectangle compute_header_bounds(Rectangle bounds, float s) const {
            const float pad = options.padding * s;
            const float inner_w = std::max(1.0f, bounds.width - pad * 2.0f);
            const float topbar_h = measure_topbar_height(inner_w, s);
            const bool has_topbar = static_cast<bool>(topbar) || options.show_traffic_lights;
            if (!has_topbar) return { 0.0f, 0.0f, 0.0f, 0.0f };
            const bool explicit_topbar = (options.topbar_height > 0.0f);
            const float topbar_top = explicit_topbar ? bounds.y : (bounds.y + pad);
            return { bounds.x, bounds.y, bounds.width, (topbar_top - bounds.y) + topbar_h };
        }
    };

} // namespace qui
