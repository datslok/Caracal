#include "runtime/runtime.h"

// Two lists of one number type, equally long, asked one question of every pair, many pairs at a time
// (docs/research/COMPARING_LISTS.md).

namespace runtime {

namespace {

// How much of two lists is compared before asking whether any pair failed: a cache line, or in a shorter list what one
// vector instruction takes on every processor.
constexpr long long longBlockBytes = 64;
constexpr long long shortBlockBytes = 16;

// The fewest elements compared in blocks; at least a short block of any type. Below it blocks gain little, and lose
// where an element was written just before (measured, docs/research/COMPARING_LISTS.md).
constexpr long long leastInBlocks = 16;

// The questions, each false for nan.
struct Same {
    template <typename Number>
    static bool holds(Number left, Number right) {
        return left == right;
    }
};

struct Less {
    template <typename Number>
    static bool holds(Number left, Number right) {
        return left < right;
    }
};

struct LessEqual {
    template <typename Number>
    static bool holds(Number left, Number right) {
        return left <= right;
    }
};

// Every pair is compared before anything is asked, so LLVM makes vector instructions of it.
template <typename Question, long long length, typename Number>
[[gnu::always_inline]] inline bool blockFails(const Number* left, const Number* right) {
    bool fails = false;
    for (long long index = 0; index < length; ++index) {
        fails |= !Question::holds(left[index], right[index]);
    }
    return fails;
}

// For at least one block: the last may overlap the one before, so nothing is left to compare one by one.
template <typename Question, long long length, typename Number>
[[gnu::always_inline]] inline bool allInBlocks(const Number* left, const Number* right, long long count) {
    const long long lastBlock = count - length;
    for (long long done = 0; done < lastBlock; done += length) {
        if (blockFails<Question, length>(left + done, right + done)) {
            return false;
        }
    }
    return !blockFails<Question, length>(left + lastBlock, right + lastBlock);
}

// A call of its own, so the short part below stays small enough to be worth putting in place.
template <typename Question, typename Number>
[[gnu::noinline]] bool allOfLongLists(const Number* left, const Number* right, long long count) {
    constexpr long long longBlock = longBlockBytes / static_cast<long long>(sizeof(Number));
    constexpr long long shortBlock = shortBlockBytes / static_cast<long long>(sizeof(Number));
    return count >= longBlock ? allInBlocks<Question, longBlock>(left, right, count)
                              : allInBlocks<Question, shortBlock>(left, right, count);
}

template <typename Question, typename Number>
[[gnu::always_inline]] inline bool allPairs(const Number* left, const Number* right, long long count) {
    if (count >= leastInBlocks) {
        // The first pair alone: lists that fail mostly do so at once.
        return Question::holds(left[0], right[0]) && allOfLongLists<Question>(left, right, count);
    }
    for (long long index = 0; index < count; ++index) {
        if (!Question::holds(left[index], right[index])) {
            return false;
        }
    }
    return true;
}

} // namespace

extern "C" {

bool caracalSameWhole8(const unsigned char* left, const unsigned char* right, long long count) {
    return allPairs<Same>(left, right, count);
}

bool caracalSameWhole16(const unsigned short* left, const unsigned short* right, long long count) {
    return allPairs<Same>(left, right, count);
}

bool caracalSameWhole32(const unsigned int* left, const unsigned int* right, long long count) {
    return allPairs<Same>(left, right, count);
}

bool caracalSameWhole64(const unsigned long long* left, const unsigned long long* right, long long count) {
    return allPairs<Same>(left, right, count);
}

bool caracalSameF32(const float* left, const float* right, long long count) {
    return allPairs<Same>(left, right, count);
}

bool caracalSameF64(const double* left, const double* right, long long count) {
    return allPairs<Same>(left, right, count);
}

bool caracalLessWhole8(const signed char* left, const signed char* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessWhole16(const short* left, const short* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessWhole32(const int* left, const int* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessWhole64(const long long* left, const long long* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessUnsigned8(const unsigned char* left, const unsigned char* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessUnsigned16(const unsigned short* left, const unsigned short* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessUnsigned32(const unsigned int* left, const unsigned int* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessUnsigned64(const unsigned long long* left, const unsigned long long* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessF32(const float* left, const float* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessF64(const double* left, const double* right, long long count) {
    return allPairs<Less>(left, right, count);
}

bool caracalLessEqualWhole8(const signed char* left, const signed char* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualWhole16(const short* left, const short* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualWhole32(const int* left, const int* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualWhole64(const long long* left, const long long* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualUnsigned8(const unsigned char* left, const unsigned char* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualUnsigned16(const unsigned short* left, const unsigned short* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualUnsigned32(const unsigned int* left, const unsigned int* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualUnsigned64(const unsigned long long* left, const unsigned long long* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualF32(const float* left, const float* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}

bool caracalLessEqualF64(const double* left, const double* right, long long count) {
    return allPairs<LessEqual>(left, right, count);
}
}

} // namespace runtime
