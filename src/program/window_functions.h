#pragma once

#include "program/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace program {

// The functions window.car and animate.car call, in windowFunctions' order. Those from `stopIfClosed` on are the
// compiler's own (src/lower/desktop_window.cpp, `isLeftOut` src/check/desktop_window.cpp), the others the runtime's
// (src/runtime/desktop_window.h).
enum class WindowFunction : std::uint8_t {
    open,
    isOpen,
    fill,
    stroke,
    clip,
    addToCurve,
    drawCurve,
    hasCurves,
    clearCurves,
    addToTrail,
    drawTrail,
    startGrid,
    addToGrid,
    drawGrid,
    pressed,
    show,
    close,
    // Stops the program if its animation was closed before its end; if a step didn't move its clock; and if its plot
    // gave another number of points than before.
    stopIfClosed,
    clockMoved,
    samePoints,
    // Whether a function given to animate is its default; known while compiling, so never an instruction.
    isLeftOut,
};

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
inline constexpr std::array clip = {Type::i64, Type::f64, Type::f64, Type::f64, Type::f64};
inline constexpr std::array addToCurve = {Type::i64, Type::i64, Type::f64, Type::f64,
                                          Type::f64, Type::f64, Type::f64, Type::f64};
inline constexpr std::array drawCurve = {Type::i64, Type::i64, Type::i64, Type::i64, Type::i64};
inline constexpr std::array hasCurves = {Type::i64};
inline constexpr std::array clearCurves = {Type::i64};
inline constexpr std::array addToTrail = {Type::i64, Type::f64, Type::f64, Type::f64, Type::f64, Type::f64};
inline constexpr std::array drawTrail = {Type::i64, Type::i64, Type::i64, Type::i64};
inline constexpr std::array startGrid = {Type::i64, Type::i64, Type::i64};
inline constexpr std::array addToGrid = {Type::i64, Type::f64};
inline constexpr std::array drawGrid = {Type::i64, Type::f64, Type::f64, Type::f64,
                                        Type::f64, Type::f64, Type::f64, Type::i64};
inline constexpr std::array pressed = {Type::i64, Type::i64};
inline constexpr std::array show = {Type::i64, Type::f64};
inline constexpr std::array close = {Type::i64};
inline constexpr std::array question = {Type::boolean};
inline constexpr std::array twoCounts = {Type::i64, Type::i64};
} // namespace window_parameters

inline constexpr std::array windowFunctions = {
    WindowFunctionRow{.name = "caracalWindowOpen", .parameters = window_parameters::open, .gives = Type::i64},
    WindowFunctionRow{.name = "caracalWindowIsOpen", .parameters = window_parameters::isOpen, .gives = Type::boolean},
    WindowFunctionRow{.name = "caracalWindowFill", .parameters = window_parameters::fill, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalWindowStroke", .parameters = window_parameters::stroke, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalWindowClip", .parameters = window_parameters::clip, .gives = Type::nothing},
    WindowFunctionRow{
        .name = "caracalWindowAddToCurve", .parameters = window_parameters::addToCurve, .gives = Type::nothing},
    WindowFunctionRow{
        .name = "caracalWindowDrawCurve", .parameters = window_parameters::drawCurve, .gives = Type::nothing},
    WindowFunctionRow{
        .name = "caracalWindowHasCurves", .parameters = window_parameters::hasCurves, .gives = Type::boolean},
    WindowFunctionRow{
        .name = "caracalWindowClearCurves", .parameters = window_parameters::clearCurves, .gives = Type::nothing},
    WindowFunctionRow{
        .name = "caracalWindowAddToTrail", .parameters = window_parameters::addToTrail, .gives = Type::nothing},
    WindowFunctionRow{
        .name = "caracalWindowDrawTrail", .parameters = window_parameters::drawTrail, .gives = Type::nothing},
    WindowFunctionRow{
        .name = "caracalWindowStartGrid", .parameters = window_parameters::startGrid, .gives = Type::nothing},
    WindowFunctionRow{
        .name = "caracalWindowAddToGrid", .parameters = window_parameters::addToGrid, .gives = Type::nothing},
    WindowFunctionRow{
        .name = "caracalWindowDrawGrid", .parameters = window_parameters::drawGrid, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalWindowPressed", .parameters = window_parameters::pressed, .gives = Type::boolean},
    WindowFunctionRow{.name = "caracalWindowShow", .parameters = window_parameters::show, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalWindowClose", .parameters = window_parameters::close, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalStopIfClosed", .parameters = window_parameters::question, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalClockMoved", .parameters = window_parameters::question, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalSamePoints", .parameters = window_parameters::twoCounts, .gives = Type::nothing},
    WindowFunctionRow{.name = "caracalIsLeftOut", .parameters = {}, .gives = Type::boolean},
};

} // namespace program
