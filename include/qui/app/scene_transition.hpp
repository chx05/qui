#pragma once

#include "../core/types.hpp"

#include <algorithm>
#include <string>

namespace qui {

    struct SceneTransition {
        enum class Phase {
            Idle = 0,
            PoppingOut,
            PoppingIn,
        };

        void show(const std::string& start_scene) {
            scene = start_scene;
            pending.clear();
            just_swapped = false;
            phase = Phase::PoppingIn;
            progress = 0.0f;
            t = 0.0f;
            min_opacity = 0.0f;
        }

        void switch_to(const std::string& new_scene, Transition mode) {
            if (scene == new_scene) return;
            if (mode == Transition::None) {
                scene = new_scene;
                pending.clear();
                phase = Phase::Idle;
                progress = 1.0f;
                t = 1.0f;
                just_swapped = true;
                return;
            }
            if (phase != Phase::Idle) return;
            pending = new_scene;
            phase = Phase::PoppingOut;
            progress = 0.0f;
            // Keep a faint window behind the fully faded contents while the
            // native window resizes. Only startup fades in from the desktop.
            min_opacity = 0.15f;
        }

        void update(float dt, Transition mode, float out_duration = 0.16f, float in_duration = 0.22f) {
            if (mode == Transition::None) {
                t = 1.0f;
                phase = Phase::Idle;
                return;
            }
            float step = std::clamp(dt, 0.0f, 1.0f / 30.0f);

            if (phase == Phase::PoppingOut) {
                const float duration = std::max(0.01f, out_duration);
                const float remaining = (1.0f - progress) * duration;
                if (step < remaining) {
                    progress += step / duration;
                    t = 1.0f - progress * progress;
                    return;
                }

                step -= remaining;
                progress = 0.0f;
                scene = pending;
                pending.clear();
                just_swapped = true;
                phase = Phase::PoppingIn;
            }
            else if (phase == Phase::PoppingIn && progress == 0.0f && step == 0.0f) {
                // GetFrameTime() can be zero on the first frame after window creation.
                step = 1.0f / 60.0f;
            }
            if (phase == Phase::PoppingIn) {
                progress = std::min(1.0f, progress + step / std::max(0.01f, in_duration));
                const float inv = 1.0f - progress;
                t = 1.0f - inv * inv * inv;

                if (progress >= 1.0f) {
                    t = 1.0f;
                    phase = Phase::Idle;
                }
            }
        }

        bool consume_just_swapped() {
            const bool v = just_swapped;
            just_swapped = false;
            return v;
        }

        const std::string& current() const { return scene; }
        float alpha() const { return min_opacity + (1.0f - min_opacity) * std::clamp(t, 0.0f, 1.0f); }
        float content_alpha() const { return std::clamp((t - 0.15f) / 0.85f, 0.0f, 1.0f); }
        float scale() const { return 0.86f + 0.14f * std::clamp(t, 0.0f, 1.0f); }
        bool is_animating() const { return phase != Phase::Idle; }

    private:
        std::string scene;
        std::string pending;
        Phase phase = Phase::Idle;
        float progress = 0.0f;
        float t = 1.0f;
        float min_opacity = 0.0f;
        bool just_swapped = false;
    };

} // namespace qui
