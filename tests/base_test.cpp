#include "test.h"

#include "base/index.h"
#include "base/interner.h"
#include "base/text_arena.h"

#include <format>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

using AppleIndex = base::Index<struct AppleTag>;
using PearIndex = base::Index<struct PearTag>;

} // namespace

// Mixing up two kinds of index is a compile error, not a wrong lookup.
static_assert(!std::is_convertible_v<AppleIndex, PearIndex>);
static_assert(!std::is_convertible_v<std::uint32_t, AppleIndex>);

TEST(anIndexVectorHandsOutIndicesInOrder) {
    base::IndexVector<AppleIndex, std::string> apples;
    CHECK_EQUAL(apples.push("red").value, 0);
    CHECK_EQUAL(apples.push("green").value, 1);
    CHECK_EQUAL(apples.push("yellow").value, 2);
    CHECK_EQUAL(apples.size(), 3);
}

TEST(anIndexVectorFindsWhatItWasGiven) {
    base::IndexVector<AppleIndex, std::string> apples;
    const AppleIndex red = apples.push("red");
    const AppleIndex green = apples.push("green");
    CHECK_EQUAL(apples[green], "green");
    CHECK_EQUAL(apples[red], "red");
    apples[red] = "dark red";
    CHECK_EQUAL(apples[red], "dark red");
}

TEST(indicesCompareByTheirNumber) {
    CHECK(AppleIndex{.value = 3} == AppleIndex{.value = 3});
    CHECK(AppleIndex{.value = 2} < AppleIndex{.value = 3});
    CHECK(AppleIndex{.value = 4} != AppleIndex{.value = 3});
}

TEST(theArenaGivesBackWhatItStored) {
    base::TextArena arena;
    CHECK_EQUAL(arena.store("velocity"), "velocity");
    CHECK_EQUAL(arena.store(""), "");
}

// Stored text never moves: views handed out earlier stay valid however much is stored after them.
TEST(theArenaKeepsEarlierTextInPlace) {
    base::TextArena arena;
    std::vector<std::string_view> stored;
    for (int number = 0; number < 20000; ++number) {
        stored.push_back(arena.store(std::format("name{}", number)));
    }
    const std::string_view huge = arena.store(std::string(3 * base::TextArena::blockBytes, 'x'));
    stored.push_back(arena.store("after"));
    CHECK_EQUAL(stored[0], "name0");
    CHECK_EQUAL(stored[12345], "name12345");
    CHECK_EQUAL(stored[19999], "name19999");
    CHECK_EQUAL(huge.size(), 3 * base::TextArena::blockBytes);
    CHECK_EQUAL(stored.back(), "after");
}

TEST(theSameNameIsInternedOnce) {
    base::Interner names;
    const base::NameId first = names.intern("velocity");
    const base::NameId again = names.intern(std::string("velo") + "city");
    CHECK(first == again);
    CHECK_EQUAL(names.size(), 1);
}

TEST(differentNamesGetDifferentNumbers) {
    base::Interner names;
    const base::NameId velocity = names.intern("velocity");
    const base::NameId Velocity = names.intern("Velocity");
    const base::NameId theta = names.intern("θ");
    CHECK(velocity != Velocity);
    CHECK(velocity != theta);
    CHECK(Velocity != theta);
    CHECK_EQUAL(names.size(), 3);
}

// Numbers follow the order names are first seen, never a hash or an address (rule 9).
TEST(namesAreNumberedInTheOrderFirstSeen) {
    base::Interner names;
    CHECK_EQUAL(names.intern("x").value, 0);
    CHECK_EQUAL(names.intern("y").value, 1);
    CHECK_EQUAL(names.intern("x").value, 0);
    CHECK_EQUAL(names.intern("z").value, 2);
}

TEST(anInternedNameGivesBackItsText) {
    base::Interner names;
    std::vector<base::NameId> ids;
    for (int number = 0; number < 20000; ++number) {
        ids.push_back(names.intern(std::format("x{}", number)));
    }
    CHECK_EQUAL(names.text(ids[0]), "x0");
    CHECK_EQUAL(names.text(ids[777]), "x777");
    CHECK_EQUAL(names.text(ids[19999]), "x19999");
    CHECK(names.intern("x777") == ids[777]);
}

// The text given to intern() may be a temporary: the interner keeps its own copy.
TEST(theInternerKeepsItsOwnCopy) {
    base::Interner names;
    base::NameId id;
    {
        std::string temporary = "position";
        id = names.intern(temporary);
        temporary = "XXXXXXXX";
    }
    CHECK_EQUAL(names.text(id), "position");
}
