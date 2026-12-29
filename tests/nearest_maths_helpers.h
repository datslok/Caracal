#pragma once

#include "test.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <string>

// Holding a maths function to the nearest answers, worked out exactly by tools/generate_nearest_maths.py.

template <typename Decimal>
bool sameNumber(Decimal a, Decimal b) {
    return a == b && std::signbit(a) == std::signbit(b);
}

// Holds the function to every row, showing the first few that miss.
template <typename Rows, typename Function>
void checkNearest(const std::string& name, const Rows& rows, Function function) {
    std::size_t misses = 0;
    for (const auto& row : rows) {
        const auto actual = function(row.x, row.y);
        if (sameNumber(actual, row.answer)) {
            continue;
        }
        if (++misses <= 3) {
            CHECK_EQUAL(std::format("{} of {} and {}: {}", name, row.x, row.y, actual),
                        std::format("{} of {} and {}: {}", name, row.x, row.y, row.answer));
        }
    }
    CHECK_EQUAL(std::format("{} of {} missed", misses, rows.size()), std::format("0 of {} missed", rows.size()));
}
