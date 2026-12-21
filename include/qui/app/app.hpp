#pragma once

#include "../backend/dpi.hpp"
#include "../backend/fonts.hpp"
#include "../backend/icons.hpp"
#include "../backend/lifecycle.hpp"
#include "../backend/ui_font.hpp"
#include "../backend/window.hpp"
#include "../core/component.hpp"
#include "../core/context.hpp"
#include "../core/style.hpp"
#include "../core/theme.hpp"
#include "../core/types.hpp"
#include "../widgets/label.hpp"
#include "../widgets/notice_modal.hpp"
#include "scene_transition.hpp"
#include "window.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace qui {

    struct AppOptions {
        float dpi_scale_mul = 1.20f;
        std::string regular_font_path = "Regular.ttf";
        std::string bold_font_path = "Bold.ttf";
        std::string icon_font_path = "Lucide.ttf";
        float regular_font_weight = 0.80f;
        float icon_font_weight = 0.0f;
        bool limit_fps_to_hz = true;
        // False caches the floating frame around an opaque GPU-rendered interior.
        // True uses the full per-pixel presenter for translucent interiors.
        bool layered_window = true;
    };

    struct App {
        std::string title;
        Colors colors;
        Transition transition_mode = Transition::PopInPopOut;
        AppOptions options;
        float dpi_scale = 1.0f;

        explicit App(std::string app_title, Colors app_colors = {},
            Transition transition = Transition::PopInPopOut, AppOptions app_options = {})
            : title(std::move(app_title)),
            colors(std::move(app_colors)),
            transition_mode(transition),
            options(std::move(app_options)) {
            detail::enable_dpi_awareness();

#if defined(_WIN32)
            SetConfigFlags(FLAG_WINDOW_UNDECORATED |
                (options.layered_window ? FLAG_WINDOW_HIDDEN : FLAG_WINDOW_RESIZABLE));
#elif defined(__APPLE__)
            SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT | FLAG_WINDOW_HIGHDPI | FLAG_VSYNC_HINT);
#else
            SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT | FLAG_VSYNC_HINT);
#endif

            InitWindow(800, 1000, title.c_str());
            SetExitKey(KEY_NULL);

#ifdef _WIN32
            if (options.limit_fps_to_hz)
            {
                const int hz = GetMonitorRefreshRate(GetCurrentMonitor());
                SetTargetFPS(hz > 0 ? hz : 60);
            }
            else
            {
                SetTargetFPS(0);
            }
#else
            SetTargetFPS(0);
#endif

            if (!detail::init(options.layered_window)) {
                CloseWindow();
                return;
            }
            detail::set_app_window_title(title);

            dpi_scale = detail::get_ui_scale() * options.dpi_scale_mul;
            font_regular = detail::load_ui_font(options.regular_font_path.c_str(), 16.0f * dpi_scale, options.regular_font_weight);
            font_super_regular = detail::load_ui_font(options.regular_font_path.c_str(), 20.0f * dpi_scale);
            font_regular_bold = detail::load_ui_font(options.bold_font_path.c_str(), 16.0f * dpi_scale);
            font_super_regular_bold = detail::load_ui_font(options.bold_font_path.c_str(), 20.0f * dpi_scale);
            font_title = detail::load_ui_font(options.bold_font_path.c_str(), 24.0f * dpi_scale);
            font_super_title = detail::load_ui_font(options.bold_font_path.c_str(), 28.0f * dpi_scale);
            detail::load_icon_font_source(options.icon_font_path.c_str());

            apply_theme(colors, dpi_scale);
            g_ctx.dpi_scale = dpi_scale;
            g_ctx.default_font_size = font_regular.pt_size;
            g_ctx.icon_font_weight = options.icon_font_weight;
            g_ctx.fonts = FontSet{
                &font_regular,
                &font_super_regular,
                &font_regular_bold,
                &font_super_regular_bold,
                &font_title,
                &font_super_title
            };

            initialized = true;
        }

        App(const App&) = delete;
        App& operator=(const App&) = delete;
        App(App&&) = delete;
        App& operator=(App&&) = delete;

        ~App() {
            if (!initialized) return;
            detail::unload_ui_font(font_regular);
            detail::unload_ui_font(font_super_regular);
            detail::unload_ui_font(font_regular_bold);
            detail::unload_ui_font(font_super_regular_bold);
            detail::unload_ui_font(font_title);
            detail::unload_ui_font(font_super_title);
            detail::unload_icon_font_source();
            detail::shutdown();
            CloseWindow();
        }

        template <typename T>
        void add_state(const std::string& name, T&& window) {
            using BaseT = std::remove_cvref_t<T>;
            static_assert(std::is_base_of_v<Window, BaseT>, "App state must be a qui::Window");

            StateEntry entry;
            if constexpr (std::is_lvalue_reference_v<T>) {
                entry.ptr = &window;
            }
            else {
                entry.owned = std::make_unique<BaseT>(std::forward<T>(window));
                entry.ptr = entry.owned.get();
            }
            if (first_state_name.empty()) first_state_name = name;
            states[name] = std::move(entry);
        }

        void swap_state(const std::string& name) {
            if (states.find(name) == states.end()) return;
            scene_transition.switch_to(name, transition_mode);
        }

        void error_popup(Label message, Label modal_title = "Error") {
            modal.show(std::move(message), std::move(modal_title));
        }

        void request_close() {
            running = false;
        }

        const std::string& current_state() const {
            return scene_transition.current();
        }

        int run(const std::string& initial_state = "") {
            if (!initialized) return 1;
            const std::string start_name = initial_state.empty() ? first_state_name : initial_state;
            auto start_it = states.find(start_name);
            if (start_it == states.end() || !start_it->second.ptr) return 1;

            resize_window_for_state(*start_it->second.ptr);
            scene_transition.show(start_name);
            if (transition_mode == Transition::None) {
                scene_transition.update(0.0f, Transition::None);
            }

            running = true;
            while (running && !detail::should_close_app()) {
                scene_transition.update(GetFrameTime(), transition_mode);
                if (scene_transition.consume_just_swapped()) {
                    auto it = states.find(scene_transition.current());
                    if (it != states.end() && it->second.ptr) {
                        resize_window_for_state(*it->second.ptr);
                    }
                }

                BeginDrawing();
                ClearBackground(BLANK);

                auto it = states.find(scene_transition.current());
                if (it != states.end() && it->second.ptr) {
                    it->second.ptr->render_frame(
                        scene_transition.alpha(),
                        scene_transition.scale(),
                        scene_transition.content_alpha(),
                        &modal,
                        [this]() { request_close(); }
                    );
                }

                EndDrawing();
            }

            return 0;
        }

    private:
        struct StateEntry {
            Window* ptr = nullptr;
            std::unique_ptr<Window> owned;
        };

        bool initialized = false;
        bool running = false;

        detail::UiFont font_regular = {};
        detail::UiFont font_super_regular = {};
        detail::UiFont font_regular_bold = {};
        detail::UiFont font_super_regular_bold = {};
        detail::UiFont font_title = {};
        detail::UiFont font_super_title = {};

        std::unordered_map<std::string, StateEntry> states;
        std::string first_state_name;
        SceneTransition scene_transition;
        NoticeModal modal;

        void resize_window_for_state(Window& win) {
            if (detail::is_app_maximized()) detail::restore_app_window();

            if (win.options.mode == WindowMode::Panel) {
                detail::fit_window_to_monitor_work_area(static_cast<int>(48.0f * dpi_scale));
            }
            else {
                const float shadow_pad = 76.0f * dpi_scale;
                const LayoutSize sz = win.measure(win.options.width * dpi_scale, 0.0f);
                const float card_h = (win.cached_card_h > 0.0f) ? win.cached_card_h : sz.height;
                const int login_w = static_cast<int>(roundf(sz.width + shadow_pad));
                const int login_h = static_cast<int>(roundf(card_h + shadow_pad));
                detail::center_window_on_current_monitor(login_w, login_h);
            }
        }
    };

} // namespace qui
