#pragma once

#include "../core/component.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>

namespace qui {

    struct TabView : Component {
        std::unordered_map<std::string, Child> views;
        Child fallback;
        std::string active_name;
        std::function<void(const std::string&)> on_fallback;

        bool expands_x() const override { return true; }
        bool expands_y() const override { return true; }

        template <typename T>
        void add(const std::string& name, T&& view) {
            views[name] = make_child(std::forward<T>(view));
        }

        template <typename T>
        void set_fallback(T&& view, std::function<void(const std::string&)> on_show = {}) {
            fallback = make_child(std::forward<T>(view));
            on_fallback = std::move(on_show);
        }

        void show(const std::string& name) {
            active_name = name;
            if (views.find(name) == views.end() && on_fallback) on_fallback(name);
        }

        Component* current() const {
            if (auto it = views.find(active_name); it != views.end() && it->second)
                return it->second.get();

            return fallback.get();
        }

        LayoutSize measure(float available_w, float available_h) override {
            if (Component* c = current()) return c->measure(available_w, available_h);
            return { 0.0f, 0.0f };
        }

        void render(Rectangle bounds) override {
            if (Component* c = current()) c->render(bounds);
        }
    };

} // namespace qui
