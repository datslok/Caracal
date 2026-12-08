#include "test.h"

#include "check/suggest.h"

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace {

// The suggested name, or "" for none, so a failure prints both names.
std::string_view suggested(std::string_view typed, std::span<const std::string_view> names) {
    const std::optional<std::size_t> index = check::closestName(typed, names);
    return index ? names[*index] : "";
}

} // namespace

TEST(editsAreCountedInCharacters) {
    CHECK_EQUAL(check::editDistance("fib", "fib"), 0u);
    CHECK_EQUAL(check::editDistance("fibb", "fib"), 1u);
    CHECK_EQUAL(check::editDistance("fb", "fib"), 1u);
    CHECK_EQUAL(check::editDistance("fob", "fib"), 1u);
    CHECK_EQUAL(check::editDistance("", "fib"), 3u);
    CHECK_EQUAL(check::editDistance("kitten", "sitting"), 3u);
    // θ is two bytes but one character.
    CHECK_EQUAL(check::editDistance("\U000003B8x", "\U000003C6x"), 1u);
}

TEST(twoNeighboursSwappedAreOneEdit) {
    CHECK_EQUAL(check::editDistance("fbi", "fib"), 1u);
    CHECK_EQUAL(check::editDistance("veolcity", "velocity"), 1u);
}

TEST(theLimitIsAThirdOfTheLetters) {
    CHECK_EQUAL(check::suggestionLimit(1), 0u);
    CHECK_EQUAL(check::suggestionLimit(2), 1u);
    CHECK_EQUAL(check::suggestionLimit(5), 1u);
    CHECK_EQUAL(check::suggestionLimit(6), 2u);
    CHECK_EQUAL(check::suggestionLimit(8), 2u);
    CHECK_EQUAL(check::suggestionLimit(9), 3u);
}

TEST(theClosestNameWithinTheLimitIsSuggested) {
    const std::array<std::string_view, 3> names = {"velocity", "value", "print"};
    CHECK_EQUAL(suggested("velocty", names), names[0]);
    CHECK_EQUAL(suggested("prnt", names), names[2]);
    CHECK_EQUAL(suggested("somethingElse", names), std::string_view(""));
}

TEST(aNameDifferingOnlyInCapitalsComesFirst) {
    const std::array<std::string_view, 2> names = {"vex", "Vel"};
    // `vel` is one edit from both; the capitals-only match wins though it comes later.
    CHECK_EQUAL(suggested("vel", names), names[1]);
}

TEST(tiesGoToTheEarliestName) {
    const std::array<std::string_view, 2> names = {"cat", "cap"};
    CHECK_EQUAL(suggested("ca", names), names[0]);
}
