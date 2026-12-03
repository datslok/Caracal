#include "runtime/runtime.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

/*
 * Every positive, finite f32's shortest digits (docs/design/numbers.md, "Printing a decimal") checked against C++'s
 * std::to_chars, as Java's Float.toString was checked (docs/research/NUMBER_TYPES.md). There are only 2^31 of them,
 * so this is a proof over the whole type, not a sample. A slow suite, run by hand (docs/architecture/testing.md);
 * the routine tests in print_decimal_test.cpp sample it. Exit code 1 on any mismatch.
 */

namespace {

constexpr std::uint32_t largestFinite = 0x7F7FFFFF;
constexpr int mismatchesShown = 10;

// Whether our digits are the library's: its scientific text read back into digits and an exponent.
bool libraryMatches(float value, runtime::ShortestDecimal ours) {
    char text[64];
    const std::to_chars_result written = std::to_chars(text, text + sizeof text, value, std::chars_format::scientific);
    const std::string scientific(text, written.ptr);
    const std::size_t e = scientific.find('e');
    std::string digits = scientific.substr(0, e);
    std::erase(digits, '.');
    int exponent = std::stoi(scientific.substr(e + 1)) - static_cast<int>(digits.size() - 1);
    while (digits.size() > 1 && digits.back() == '0') {
        digits.pop_back();
        ++exponent;
    }
    return digits == std::to_string(ours.digits) && exponent == ours.exponent;
}

struct Share {
    std::uint32_t first;
    std::uint32_t last;
    std::vector<std::uint32_t> mismatches;
    std::uint64_t mismatchCount = 0;
};

void check(Share& share) {
    for (std::uint32_t bits = share.first; bits <= share.last; ++bits) {
        const float value = std::bit_cast<float>(bits);
        if (libraryMatches(value, runtime::shortestDecimal(value))) {
            continue;
        }
        if (share.mismatches.size() < mismatchesShown) {
            share.mismatches.push_back(bits);
        }
        ++share.mismatchCount;
    }
}

} // namespace

int main() {
    const std::uint32_t threadCount = std::max(1u, std::thread::hardware_concurrency());
    std::vector<Share> shares;
    const std::uint32_t size = largestFinite / threadCount + 1;
    for (std::uint32_t first = 1; first <= largestFinite; first += size) {
        shares.push_back({.first = first, .last = std::min(largestFinite, first + size - 1), .mismatches = {}});
        if (largestFinite - first < size) {
            break;
        }
    }
    {
        std::vector<std::jthread> threads;
        for (Share& share : shares) {
            threads.emplace_back([&share] { check(share); });
        }
    }
    std::uint64_t mismatchCount = 0;
    for (const Share& share : shares) {
        mismatchCount += share.mismatchCount;
        for (std::uint32_t bits : share.mismatches) {
            const runtime::ShortestDecimal ours = runtime::shortestDecimal(std::bit_cast<float>(bits));
            std::printf("mismatch: bits %08X, ours %llue%d\n", bits, ours.digits, ours.exponent);
        }
    }
    std::printf("%u f32s checked, %llu mismatches\n", largestFinite, static_cast<unsigned long long>(mismatchCount));
    return mismatchCount == 0 ? 0 : 1;
}
