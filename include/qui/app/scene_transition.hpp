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
            phase = Phase::PoppingIn;
            progress = 0.0f;
            t = 0.0f;
            skip_frames = 1;
        }

        void switch_to(const std::string& new_scene, Transition mode) {
            if (scene == new_scene) return;
            if (mode == Transition::None) {
                scene = new_scene;
                pending.clear();
                phase = Phase::Idle;
                progress = 1.0f;
                t = 1.0f;
                skip_frames = 0;
                just_swapped = true;
                return;
            }
            if (phase != Phase::Idle) return;
            pending = new_scene;
            phase = Phase::PoppingOut;
            progress = 0.0f;
        }

        void update(float dt, Transition mode, float out_duration = 0.16f, float in_duration = 0.22f) {
            if (mode == Transition::None) {
                t = 1.0f;
                phase = Phase::Idle;
                return;
            }
            if (skip_frames > 0) {
                --skip_frames;
                return;
            }
            const float safe_dt = std::clamp(dt, 0.0f, 1.0f / 30.0f);

            if (phase == Phase::PoppingOut) {
                progress = std::min(1.0f, progress + safe_dt / std::max(0.01f, out_duration));
                t = 1.0f - (progress * progress);

                if (progress >= 1.0f) {
                    t = 0.0f;
                    progress = 0.0f;
                    scene = pending;
                    pending.clear();
                    just_swapped = true;
                    skip_frames = 1;
                    phase = Phase::PoppingIn;
                }
            }
            else if (phase == Phase::PoppingIn) {
                progress = std::min(1.0f, progress + safe_dt / std::max(0.01f, in_duration));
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
        float alpha() const { return std::clamp(t, 0.0f, 1.0f); }
        float content_alpha() const { return std::clamp((t - 0.15f) / 0.85f, 0.0f, 1.0f); }
        float scale() const { return 0.86f + 0.14f * std::clamp(t, 0.0f, 1.0f); }
        bool is_animating() const { return phase != Phase::Idle; }

    private:
        std::string scene;
        std::string pending;
        Phase phase = Phase::Idle;
        float progress = 0.0f;
        float t = 1.0f;
        int skip_frames = 0;
        bool just_swapped = false;
    };

} // namespace qui
