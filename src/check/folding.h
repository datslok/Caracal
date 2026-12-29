#pragma once

#include "base/big_integer.h"
#include "program/program.h"

#include <optional>

// One step of a formula worked out while compiling, as the program would to the bit: on written numbers as they are
// checked, and on numbers with a type (known_values.cpp).

namespace check {

// expressions.cpp: the same library functions for `//` and `%` as the program's; each decimal type its own steps.
double foldDecimal(program::Op operation, double a, double b);
float foldDecimal(program::Op operation, float a, float b);
// Exactly; `/` is never one of them, as it gives a decimal.
base::BigInteger foldWhole(program::Op operation, const base::BigInteger& a, const base::BigInteger& b);
// The one of the whole type it is equal to mod 2^bits, 300 as a u8's 44 (docs/design/wrapping.md).
base::BigInteger goneRoundInto(const base::BigInteger& number, program::Type type);

// maths.cpp: the square root, sine and cosine; then `floor`, `round` and `trunc`, still a decimal.
double decimalAnswerOf(program::MathsFunction function, double number);
float decimalAnswerOf(program::MathsFunction function, float number);
double roundedAs(program::MathsFunction function, double value);

// clamp.cpp: the number kept inside; none when nothing is left inside, a nan end included.
std::optional<double> clampedDecimal(double number, double start, double end, bool openStart, bool openEnd);
std::optional<float> clampedDecimal(float number, float start, float end, bool openStart, bool openEnd);

} // namespace check
