#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <type_traits>

namespace qui {

    using widget_id_t = uint32_t;
    using icon_codepoint_t = uint32_t;
    using callback_t = std::function<void()>;
    using text_validator_t = std::function<bool(std::string_view)>;
    using tab_select_callback_t = std::function<void(const std::string&)>;
    using overlay_fn_t = std::function<void()>;

    template <typename T>
    concept IconCode = std::is_enum_v<T> || std::is_integral_v<T>;

    template <IconCode T>
    constexpr icon_codepoint_t to_icon_codepoint(T icon) {
        return static_cast<icon_codepoint_t>(icon);
    }

    enum class TextSize {
        Default = 0,
        Regular,
        SuperRegular,
        Title,
        SuperTitle,
    };

    enum class Transition {
        None = 0,
        PopInPopOut,
    };

    enum class WindowMode {
        Card = 0,
        Panel,
    };

    enum class Align {
        Start = 0,
        Center,
        End,
        Stretch,
    };

} // namespace qui
