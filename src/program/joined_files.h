#pragma once

#include <algorithm>
#include <array>
#include <string_view>

namespace program {

// The one name of window.car's that a program sees (docs/design/window.md).
inline constexpr std::string_view windowName = "Window";

// Those of animate.car's (docs/design/animations.md); a program naming one of the first two gets the file.
inline constexpr std::array<std::string_view, 2> animateNames = {"animate", "animateAll"};
inline constexpr std::array<std::string_view, 11> animationNames = {
    animateNames[0], animateNames[1], "overlay",           "line",        "circle", "dots", "surface",
    "box",           "Picture",       "AnimationSettings", "PlotSettings"};

inline bool isAnimationName(std::string_view name) {
    return std::ranges::contains(animationNames, name);
}

} // namespace program
