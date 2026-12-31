#pragma once

#include <algorithm>
#include <array>
#include <string_view>

namespace program {

// The one name of window.car's that a program sees (docs/design/window.md).
inline constexpr std::string_view windowName = "Window";

// Those of animate.car's (docs/design/animations.md); a program naming the first gets the file.
inline constexpr std::string_view animateName = "animate";
inline constexpr std::array<std::string_view, 6> animationNames = {animateName, "overlay", "line",
                                                                   "circle",    "Picture", "AnimationSettings"};

inline bool isAnimationName(std::string_view name) {
    return std::ranges::contains(animationNames, name);
}

} // namespace program
