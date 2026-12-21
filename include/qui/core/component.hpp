#pragma once

#include "../backend/raylib_api.hpp"
#include "id.hpp"
#include "types.hpp"

#include <memory>
#include <type_traits>
#include <utility>

namespace qui {

    struct LayoutSize {
        float width = 0.0f;
        float height = 0.0f;
    };

    struct Component {
        widget_id_t id = next_widget_id();

        Component() = default;
        Component(const Component&) : id(next_widget_id()) {}
        Component& operator=(const Component&) { return *this; }
        Component(Component&& other) noexcept : id(other.id) {}
        Component& operator=(Component&& other) noexcept {
            if (this != &other) id = other.id;
            return *this;
        }
        virtual ~Component() = default;

        virtual LayoutSize measure(float available_w, float available_h) = 0;
        virtual void render(Rectangle bounds) = 0;
        virtual bool expands_x() const { return false; }
        virtual bool expands_y() const { return false; }
    };

    struct Child {
        Component* ptr = nullptr;
        std::unique_ptr<Component> owned;

        Child() = default;
        explicit Child(Component* non_owning) : ptr(non_owning) {}
        explicit Child(std::unique_ptr<Component> own) : ptr(own.get()), owned(std::move(own)) {}

        Child(const Child&) = delete;
        Child& operator=(const Child&) = delete;
        Child(Child&&) noexcept = default;
        Child& operator=(Child&&) noexcept = default;

        Component* get() const { return ptr; }
        Component* operator->() const { return ptr; }
        Component& operator*() const { return *ptr; }
        explicit operator bool() const { return ptr != nullptr; }
    };

    template <typename T>
    Child make_child(T&& item) {
        using BaseT = std::remove_cvref_t<T>;
        static_assert(std::is_base_of_v<Component, BaseT>, "Child must derive from qui::Component");
        if constexpr (std::is_lvalue_reference_v<T>) {
            return Child(&item);
        }
        else {
            return Child(std::make_unique<BaseT>(std::forward<T>(item)));
        }
    }

} // namespace qui
