#include "runtime/runtime.h"

namespace runtime {

namespace {

// Every whole number up to 2^53 in size is exact as an f64.
constexpr long long exactLimit = 1LL << 53;

int orderOf(double left, double right) {
    if (left < right) {
        return orderLess;
    }
    if (left > right) {
        return orderGreater;
    }
    return left == right ? orderEqual : orderUnordered;
}

// A whole number past 2^53 in size against a decimal inside the whole number's type: the decimal's whole part is
// exact as that type, so the two compare as whole numbers, and if equal the decimal's fraction (exact too) decides.
template <typename Whole>
int orderPastExact(Whole whole, double decimal) {
    const Whole wholePart = static_cast<Whole>(decimal);
    if (whole != wholePart) {
        return whole < wholePart ? orderLess : orderGreater;
    }
    const double fraction = decimal - static_cast<double>(wholePart);
    return fraction > 0 ? orderLess : fraction < 0 ? orderGreater : orderEqual;
}

} // namespace

extern "C" {

/*
 * CPython's float_richcompare without its big numbers (docs/research/COMPARISONS.md): below 2^53 the whole number
 * converts exactly, the one check almost every comparison takes; past it, a decimal outside an i64's range is settled
 * by its sign, and one inside by whole parts.
 */
int caracalCompareWholeDecimal(long long whole, double decimal) {
    if (-exactLimit <= whole && whole <= exactLimit) {
        return orderOf(static_cast<double>(whole), decimal);
    }
    if (decimal != decimal) {
        return orderUnordered;
    }
    if (decimal >= 0x1p63) {
        return orderLess;
    }
    if (decimal < -0x1p63) {
        return orderGreater;
    }
    return orderPastExact(whole, decimal);
}

int caracalCompareUnsignedDecimal(unsigned long long whole, double decimal) {
    if (whole <= static_cast<unsigned long long>(exactLimit)) {
        return orderOf(static_cast<double>(whole), decimal);
    }
    if (decimal != decimal) {
        return orderUnordered;
    }
    if (decimal >= 0x1p64) {
        return orderLess;
    }
    if (decimal < 0) {
        return orderGreater;
    }
    return orderPastExact(whole, decimal);
}
}

} // namespace runtime
