#pragma once

#include "types.hpp"

#include <cstdint>

namespace qui {

    inline widget_id_t hash_id(const char* str) {
        widget_id_t h = 2166136261u;
        if (!str) return h;
        while (*str) {
            h ^= static_cast<uint8_t>(*str++);
            h *= 16777619u;
        }
        return h;
    }

    inline widget_id_t hash_id_with_seed(const char* str, widget_id_t seed) {
        widget_id_t h = 2166136261u ^ seed;
        if (str) {
            while (*str) {
                h ^= static_cast<uint8_t>(*str++);
                h *= 16777619u;
            }
        }
        return h;
    }

    inline widget_id_t next_widget_id() {
        static widget_id_t counter = 1u;
        return counter++;
    }

} // namespace qui
