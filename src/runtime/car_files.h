#pragma once

#include <span>

namespace runtime {

// The texts of the runtime's files written in Caracal, embedded when Caracal was built. The compiler's side of it.
std::span<const unsigned char> windowCar();
std::span<const unsigned char> animateCar();

} // namespace runtime
