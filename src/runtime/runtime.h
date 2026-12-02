#pragma once

/*
 * The code Caracal's programs carry beyond their own lines (docs/architecture/runtime.md): freestanding C++ with no
 * C library and no includes. Clang compiles it to LLVM bitcode that lowering merges into each program using it; GCC
 * compiles the same files into the compiler, so folding written numbers gives exactly what the program would.
 * Each function a program calls is extern "C", so lowering finds it by its plain name.
 */

namespace runtime {

extern "C" {

// Python's `//` on decimals: a // b rounded down, so (a // b) * b + a % b is a, as near as decimals allow. A zero
// divisor follows IEEE: floor(a / 0.0), so inf, -inf or nan (docs/design/numbers.md).
double caracalFloorDivide(double dividend, double divisor);

// Python's `%` on decimals: the remainder takes the divisor's sign; by a zero divisor, nan.
double caracalRemainder(double dividend, double divisor);

// C's fmod, exact: the remainder of dividend / divisor taking the dividend's sign.
double caracalFmod(double dividend, double divisor);
}

} // namespace runtime
