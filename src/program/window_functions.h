#pragma once

#include "program/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace program {

// The runtime's functions window.car calls (src/runtime/desktop_window.h), in windowFunctions' order.
enum class WindowFunction : std::uint8_t { open, isOpen, fill, stroke, pressed, show };

struct WindowFunctionRow {
    // In Caracal and in the runtime alike.
    std::string_view name;
    std::span<const Type> parameters;
    // An i64, a bool or nothing.
    Type gives;
};

namespace window_parameters {
inline constexpr std::array open = {Type::i64, Type::i64};
inline constexpr std::array isOpen = {Type::i64};
inline constexpr std::array fill = {Type::i64, Type::f64, Type::f64, Type::f64,
                                    Type::f64, Type::i64, Type::i64, Type::i64};
inline constexpr std::array stroke = {Type::i64, Type::f64, Type::f64, Type::f64, Type::f64,
                                      Type::f64, Type::i64, Type::i64, Type::i64};
inline constexpr std::array pressed = {Type::i64, Type::i64};
inline constexpr std::array show = {Type::i64, Type::f64};
} // namespace window_parameters

// The one name of window.car's that a program sees (docs/design/window.md).
inline constexpr std::string_view windowName = "Window";

inline constexpr std::array windowFunctions = {
    WindowFunctionRow{.name = "caracalWindowOpen", .parameters = window_parameters::open, .gives = Type::i64},
    WindowFunctionRow{.name = "caracalWindowIsOpen", .parameters = window_parameters::isOpen, .gives = Type::boolean},
    WindowFunctionRow{.name = "caracalWindowFill", .parameters = window_parameters::fill, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalWindowStroke", .parameters = window_parameters::stroke, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalWindowPressed", .parameters = window_parameters::pressed, .gives = Type::boolean},
    WindowFunctionRow{.name = "caracalWindowShow", .parameters = window_parameters::show, .gives = Type::nothing},
};

} // namespace program
