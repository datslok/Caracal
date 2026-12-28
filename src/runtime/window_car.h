#pragma once

#include <span>

namespace runtime {

// window.car's text, the struct Window as Caracal code, embedded when Caracal was built. The compiler's side of it.
std::span<const unsigned char> windowCar();

} // namespace runtime
