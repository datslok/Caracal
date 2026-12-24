#include "runtime/runtime.h"

namespace runtime {

namespace {

// Every whole number up to 2^53 in size is exact as an f64.
constexpr long long exactLimit = 1LL << 53;

// How much of two lists is compared before asking whether any of it differed: a cache line, or in a shorter list what
// one vector instruction takes on every processor.
constexpr long long longBlockBytes = 64;
constexpr long long shortBlockBytes = 16;

// The fewest elements compared in blocks; at least a short block of any type. Below it blocks gain little, and lose
// where an element was written just before (measured, docs/research/COMPARING_LISTS.md).
constexpr long long leastInBlocks = 16;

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

// Every pair is compared before anything is asked, so LLVM makes vector instructions of it.
template <long long length, typename Number>
[[gnu::always_inline]] inline bool blockDiffers(const Number* left, const Number* right) {
    bool differs = false;
    for (long long index = 0; index < length; ++index) {
        differs |= left[index] != right[index];
    }
    return differs;
}

// For at least one block: the last may overlap the one before, so nothing is left to compare one by one.
template <long long length, typename Number>
[[gnu::always_inline]] inline bool sameInBlocks(const Number* left, const Number* right, long long count) {
    const long long lastBlock = count - length;
    for (long long done = 0; done < lastBlock; done += length) {
        if (blockDiffers<length>(left + done, right + done)) {
            return false;
        }
    }
    return !blockDiffers<length>(left + lastBlock, right + lastBlock);
}

// A call of its own, so the short part below stays small enough to be worth putting in place.
template <typename Number>
[[gnu::noinline]] bool sameLongLists(const Number* left, const Number* right, long long count) {
    constexpr long long longBlock = longBlockBytes / static_cast<long long>(sizeof(Number));
    constexpr long long shortBlock = shortBlockBytes / static_cast<long long>(sizeof(Number));
    return count >= longBlock ? sameInBlocks<longBlock>(left, right, count)
                              : sameInBlocks<shortBlock>(left, right, count);
}

template <typename Number>
[[gnu::always_inline]] inline bool sameNumbers(const Number* left, const Number* right, long long count) {
    if (count >= leastInBlocks) {
        // The first pair alone: lists that differ mostly do so at once.
        return left[0] == right[0] && sameLongLists(left, right, count);
    }
    for (long long index = 0; index < count; ++index) {
        if (left[index] != right[index]) {
            return false;
        }
    }
    return true;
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

bool caracalSameWhole8(const unsigned char* left, const unsigned char* right, long long count) {
    return sameNumbers(left, right, count);
}

bool caracalSameWhole16(const unsigned short* left, const unsigned short* right, long long count) {
    return sameNumbers(left, right, count);
}

bool caracalSameWhole32(const unsigned int* left, const unsigned int* right, long long count) {
    return sameNumbers(left, right, count);
}

bool caracalSameWhole64(const unsigned long long* left, const unsigned long long* right, long long count) {
    return sameNumbers(left, right, count);
}

bool caracalSameF32(const float* left, const float* right, long long count) {
    return sameNumbers(left, right, count);
}

bool caracalSameF64(const double* left, const double* right, long long count) {
    return sameNumbers(left, right, count);
}
}

} // namespace runtime
