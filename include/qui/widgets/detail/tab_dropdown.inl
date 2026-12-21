#pragma once

// Included by tabs_list.hpp after the TabsList definition.
namespace qui {

    inline void TabsList::open_dropdown(Rectangle trigger_rect, float s) {
        plus_btn_rect = trigger_rect;
        dropdown_anchor = { trigger_rect.x, trigger_rect.y + trigger_rect.height + 4.0f * s };
        dropdown_open = true;
        dropdown_closing = false;
        dropdown_progress = 1.0f - std::cbrtf(std::clamp(1.0f - dropdown_t, 0.0f, 1.0f));
        dropdown_opened_frame = g_ctx.frame_index;
        g_ctx.popup_active_this_frame = true;
        g_ctx.focused_input_id = 0;
    }

    inline void TabsList::close_dropdown() {
        if (!dropdown_open || dropdown_closing) return;
        if (!options.animate_dropdown) {
            dropdown_open = false;
            dropdown_closing = false;
            dropdown_progress = 0.0f;
            dropdown_t = 0.0f;
            return;
        }
        dropdown_closing = true;
        dropdown_progress = std::sqrt(std::clamp(1.0f - dropdown_t, 0.0f, 1.0f));
    }

    inline bool TabsList::render_dropdown(Rectangle bar_bounds, float s, float dt, std::string& out_selected_title) {
        if (!dropdown_open) {
            dropdown_t = 0.0f;
            dropdown_progress = 0.0f;
            dropdown_closing = false;
            return false;
        }

        const float safe_dt = std::clamp(dt, 0.0f, 1.0f / 30.0f);
        if (!options.animate_dropdown) {
            if (dropdown_closing) {
                dropdown_open = false;
                dropdown_closing = false;
                dropdown_t = 0.0f;
                dropdown_progress = 0.0f;
                return false;
            }
            dropdown_progress = 1.0f;
            dropdown_t = 1.0f;
        }
        else if (dropdown_closing) {
            dropdown_progress = std::min(1.0f, dropdown_progress + safe_dt / 0.12f);
            dropdown_t = 1.0f - dropdown_progress * dropdown_progress;
            if (dropdown_progress >= 1.0f) {
                dropdown_open = false;
                dropdown_closing = false;
                dropdown_progress = 0.0f;
                dropdown_t = 0.0f;
                return false;
            }
        }
        else {
            dropdown_progress = std::min(1.0f, dropdown_progress + safe_dt / 0.16f);
            const float inv = 1.0f - dropdown_progress;
            dropdown_t = 1.0f - inv * inv * inv;
        }

        if (!dropdown_closing) {
            g_ctx.popup_active_this_frame = true;
        }

        const int item_count = static_cast<int>(options.available_tabs.size());
        if (dropdown_hovers.size() != options.available_tabs.size()) {
            dropdown_hovers.assign(options.available_tabs.size(), 0.0f);
        }

        const float pad = 6.0f * s;
        const float spacing = 3.0f * s;
        float max_label_w = 0.0f;
        float max_label_h = 0.0f;
        std::vector<LayoutSize> label_sizes;
        label_sizes.reserve(static_cast<size_t>(item_count));
        for (int i = 0; i < item_count; ++i) {
            const LayoutSize lsz = options.available_tabs[static_cast<size_t>(i)].measure(FLT_MAX, FLT_MAX, TextSize::Regular, false);
            label_sizes.push_back(lsz);
            max_label_w = std::max(max_label_w, lsz.width);
            max_label_h = std::max(max_label_h, lsz.height);
        }
        const float item_w = std::max(145.0f * s, max_label_w + 20.0f * s);
        const float item_h = std::max(28.0f * s, max_label_h + 8.0f * s);
        const float menu_w = item_w + pad * 2.0f;
        const float menu_h = pad * 2.0f + item_count * item_h + std::max(0, item_count - 1) * spacing;
        const float anchor_x = std::clamp(dropdown_anchor.x, bar_bounds.x, std::max(bar_bounds.x, bar_bounds.x + bar_bounds.width - menu_w));
        const Rectangle menu_rect = { anchor_x, dropdown_anchor.y, menu_w, menu_h };

        int selected_index = -1;
        std::vector<float> hovers_copy(static_cast<size_t>(item_count), 0.0f);

        if (!dropdown_closing) {
            g_ctx.bypass_popup_block = true;
            const Vector2 m = GetMousePosition();
            const bool just_opened = (dropdown_opened_frame == g_ctx.frame_index);
            const bool mouse_in_menu = CheckCollisionPointRec(m, menu_rect);

            for (int i = 0; i < item_count; ++i) {
                const Rectangle item_rect = {
                    menu_rect.x + pad,
                    menu_rect.y + pad + static_cast<float>(i) * (item_h + spacing),
                    item_w,
                    item_h
                };
                const widget_id_t item_wid = hash_id_with_seed("TabDropItem", id ^ static_cast<widget_id_t>(i + 1));
                bool hovered = false;
                bool held = false;
                if (item_behavior(item_wid, !just_opened && CheckCollisionPointRec(m, item_rect), &hovered, &held)) {
                    selected_index = i;
                    close_dropdown();
                }
                float& h = dropdown_hovers[static_cast<size_t>(i)];
                h = hovered ? 1.0f : 0.0f;
                hovers_copy[static_cast<size_t>(i)] = h;
            }

            if (!just_opened && ((!mouse_in_menu && g_ctx.active_item_id == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ESCAPE))) {
                close_dropdown();
            }
            g_ctx.bypass_popup_block = false;
        }
        else {
            for (int i = 0; i < item_count; ++i) {
                hovers_copy[static_cast<size_t>(i)] = dropdown_hovers[static_cast<size_t>(i)];
            }
        }

        if (dropdown_open) {
            const float alpha = std::clamp(dropdown_t, 0.0f, 1.0f);
            const float scale = options.animate_dropdown ? (0.80f + 0.20f * alpha) : 1.0f;
            const std::vector<Label> labels_copy = options.available_tabs;

            g_ctx.deferred_overlays.push_back([=]() {
                if (alpha < 0.001f) return;

                // Scale from the top-left corner (menu_rect.x, menu_rect.y)
                const Rectangle scaled_menu = {
                    menu_rect.x,
                    menu_rect.y,
                    menu_rect.width * scale,
                    menu_rect.height * scale
                };
                const Shadow drop_sh = g_style.dropdown_shadow;
                detail::draw_sdf_rect(
                    scaled_menu,
                    10.0f * s * scale,
                    g_style.color(ColorSlot::PopupBg).with_alpha(alpha).to_color(),
                    g_style.popup_border_size,
                    g_style.color(ColorSlot::Border).with_alpha(alpha).to_color(),
                    drop_sh.spread * s * scale,
                    { drop_sh.offset.x * s * scale, drop_sh.offset.y * s * scale },
                    drop_sh.effective_color(alpha).to_color()
                );

                for (int i = 0; i < item_count; ++i) {
                    const float h = hovers_copy[static_cast<size_t>(i)];
                    const Rectangle item_rect = {
                        scaled_menu.x + pad * scale,
                        scaled_menu.y + (pad + static_cast<float>(i) * (item_h + spacing)) * scale,
                        item_w * scale,
                        item_h * scale
                    };

                    if (h > 0.01f) {
                        const Rgba col = g_style.color(ColorSlot::Button).with_alpha(alpha * h);
                        detail::draw_sdf_rect(item_rect, 6.0f * s * scale, col.to_color());
                    }

                    const Rgba text_col = Rgba::lerp(
                        g_style.color(ColorSlot::TabTextInactive),
                        g_style.color(ColorSlot::TabTextActive),
                        h
                    );
                    const float lbl_h = label_sizes[static_cast<size_t>(i)].height * scale;
                    const Rectangle lbl_rect = {
                        item_rect.x + 10.0f * s * scale,
                        item_rect.y + (item_rect.height - lbl_h) * 0.5f,
                        std::max(0.0f, item_rect.width - 20.0f * s * scale),
                        lbl_h
                    };
                    labels_copy[static_cast<size_t>(i)].render(lbl_rect, &text_col, alpha, TextSize::Regular, false, scale);
                }
                });
        }

        if (selected_index >= 0) {
            tabs.push_back(TabItemData{ next_tab_id++, options.available_tabs[static_cast<size_t>(selected_index)] });
            active_tab_id = tabs.back().tab_id;
            scroll_to_end = true;
            out_selected_title = tabs.back().label.text();
            return true;
        }
        return false;
    }

} // namespace qui
