#pragma once

#include "../backend/scissor.hpp"
#include "../backend/shapes.hpp"
#include "../core/color.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"
#include "../core/types.hpp"
#include "../layout/list.hpp"
#include "../layout/split_row.hpp"
#include "button.hpp"
#include "divider.hpp"
#include "modal.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <span>
#include <string>

namespace qui {

    struct ModalStep {
        Component& body;
        float width;
        std::function<bool()> can_advance;
        callback_t on_next;
    };

    struct StepModal {
        Modal modal;
        Button back{ "Cancel", { .width = 96.0f, .profile = Profile::Neutral } };
        Button next{ "Next", { .width = 96.0f, .profile = Profile::Primary } };
        std::string finish_label = "Finish";
        std::size_t step = 0, previous = 0;
        float duration = 0.24f, progress = 1.0f;
        bool advance = false;

        void show() {
            previous = step = 0;
            progress = 1.0f;
            modal.scroll.options.scrollable = false;
            modal.show();
        }

        void change_step(std::size_t target) {
            previous = step;
            step = target;
            progress = 0.0f;
            g_ctx.focused_input_id = 0;
        }

        // Keep both pages at their own measured sizes while the viewport changes around them.
        struct Pages : Component {
            Component& from;
            Component& to;
            LayoutSize start, end;
            float t;
            bool forward;

            Pages(Component& from, Component& to, LayoutSize start, LayoutSize end, float t, bool forward)
                : from(from), to(to), start(start), end(end), t(t), forward(forward) {}

            LayoutSize measure(float, float) override {
                return { lerp_f(start.width, end.width, t), lerp_f(start.height, end.height, t) };
            }

            bool expands_y() const override { return true; }

            void render(Rectangle bounds) override {
                if (t >= 1.0f) {
                    to.render(bounds);
                    return;
                }
                const float gap = 16.0f * g_ctx.dpi_scale;
                const float split = bounds.x + (bounds.width + gap) * (forward ? 1.0f - t : t);
                detail::push_scissor(bounds);
                from.render({ forward ? split - gap - start.width : split, bounds.y, start.width, start.height });
                to.render({ forward ? split : split - gap - end.width, bounds.y, end.width, end.height });
                detail::pop_scissor();
            }
        };

        struct Actions : SplitRow {
            Button& next;
            const ModalStep& current;
            std::size_t step, count;

            Actions(StepModal& dialog, std::span<const ModalStep> steps)
                : SplitRow(dialog.back, dialog.next), next(dialog.next), current(steps[dialog.step]),
                step(dialog.step), count(steps.size()) {}

            float indicator_height() const {
                return count > 1 ? 12.0f * g_ctx.dpi_scale : 0.0f;
            }

            LayoutSize measure(float width, float height) override {
                auto size = SplitRow::measure(width, height);
                size.height += indicator_height();
                return size;
            }

            void render(Rectangle bounds) override {
                // Validate after this frame's text edits and selection changes.
                next.options.disabled = current.can_advance && !current.can_advance();
                bounds.height -= indicator_height();
                SplitRow::render(bounds);
                if (count < 2) return;
                const float d = 6.0f * g_ctx.dpi_scale;
                const float y = bounds.y + bounds.height + indicator_height() - d;
                const float pitch = 10.0f * g_ctx.dpi_scale;
                for (std::size_t i = 0; i < count; ++i) {
                    const float x = bounds.x + bounds.width - d - static_cast<float>(count - 1 - i) * pitch;
                    const auto slot = i == step ? ColorSlot::Text : ColorSlot::TextDisabled;
                    detail::draw_sdf_rect({ x, y, d, d }, d * 0.5f, apply_content_alpha(g_style.color(slot).to_color()));
                }
            }
        };

        // Steps are borrowed for this call. Each body handles its own scrolling above the fixed actions.
        bool render_overlay(Rectangle parent, std::span<const ModalStep> steps, bool enabled = true) {
            if (!modal.open || step >= steps.size()) return false;
            const auto& current = steps[step];
            const bool last = step + 1 == steps.size();
            back.label = step ? "Back" : "Cancel";
            next.label = last ? finish_label : "Next";
            modal.on_escape = back.on_click = [this] {
                if (step) change_step(step - 1);
                else modal.close();
            };
            advance = false;
            next.on_click = [this] { advance = true; };

            const float s = g_ctx.dpi_scale;
            const float pad = 2.0f * modal.scroll.options.padding * s;
            const auto limit = Modal::size_limit(parent);
            constexpr float gap = 14.0f;
            VerticalList footer({ .gap = gap, .align = Align::Stretch }, Divider{}, Actions(*this, steps));
            const float max_h = std::max(0.0f, limit.height - pad - footer.measure(limit.width, limit.height).height - gap * s);
            auto size = [&](const ModalStep& page) {
                const float w = std::max(0.0f, std::min(limit.width, page.width * s) - pad);
                return LayoutSize{ w, std::min(max_h, page.body.measure(w, max_h).height) };
            };

            progress = duration > 0 ? std::min(1.0f, progress + std::clamp(GetFrameTime(), 0.0f, 0.05f) / duration) : 1.0f;
            if (progress >= 1.0f || previous >= steps.size()) previous = step;
            const float t = progress * progress * (3.0f - 2.0f * progress);
            const auto end = size(current);
            const auto start = previous == step ? end : size(steps[previous]);
            Pages pages(steps[previous].body, current.body, start, end, t, step > previous);
            modal.width = (lerp_f(start.width, end.width, t) + pad) / s;
            VerticalList layout({ .gap = gap, .align = Align::Stretch }, pages, footer);
            modal.render_overlay(parent, layout, enabled && previous == step);
            if (!advance) return false;
            if (current.on_next) current.on_next();
            if (last) modal.close();
            else change_step(step + 1);
            return last;
        }
    };

} // namespace qui
