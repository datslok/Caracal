#pragma once

#include <compare>
#include <cstdint>

namespace base {

/*
 * A place in the source as one number: every loaded file gets its own stretch of numbers, one per byte plus one for
 * its end, so a position alone says which file and where (Clang's and Carbon's way). Turned into line and column
 * only when a message is printed (source/), so tokens stay small and sorting messages is comparing numbers.
 */
struct Position {
    std::uint32_t value = 0;

    auto operator<=>(const Position&) const = default;
};

// The stretch of source a message points at: the part underlined.
struct Span {
    Position start;
    std::uint32_t length = 0;
};

} // namespace base
