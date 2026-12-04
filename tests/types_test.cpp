#include "test.h"

#include "program/types.h"

using program::BuiltKind;
using program::Type;
using program::TypeTable;

// Asking twice for one shape gives one type, so two intervals of u8 have the same type and can meet.
TEST(aBuiltTypeIsTheSameEachTimeItIsAskedFor) {
    TypeTable types;
    const Type first = types.intern({.kind = BuiltKind::interval, .element = Type::u8});
    const Type again = types.intern({.kind = BuiltKind::interval, .element = Type::u8});
    CHECK(first == again);
    CHECK_EQUAL(types.size(), 1);
}

TEST(anotherElementOrKindIsAnotherType) {
    TypeTable types;
    const Type intervalOfU8 = types.intern({.kind = BuiltKind::interval, .element = Type::u8});
    const Type intervalOfI64 = types.intern({.kind = BuiltKind::interval, .element = Type::i64});
    const Type rangeOfU8 = types.intern({.kind = BuiltKind::range, .element = Type::u8});
    CHECK(intervalOfU8 != intervalOfI64);
    CHECK(intervalOfU8 != rangeOfU8);
    CHECK(intervalOfI64 != rangeOfU8);
    CHECK(types.shape(rangeOfU8).kind == BuiltKind::range);
    CHECK(types.shape(intervalOfI64).element == Type::i64);
}

// A built type is none of the named ones, so every test on a number type answers no.
TEST(aBuiltTypeIsNoNamedType) {
    TypeTable types;
    const Type built = types.intern({.kind = BuiltKind::interval, .element = Type::i8});
    CHECK(program::isBuilt(built));
    CHECK(!program::isNumber(built));
    CHECK(built != Type::boolean);
    CHECK(built != Type::nothing);
    CHECK(!program::isBuilt(Type::boolean));
    CHECK(!program::isBuilt(Type::f64));
}

// Its name as Caracal writes a box's label (docs/design/syntax.md, brackets).
TEST(aBuiltTypeIsNamedAsCaracalWritesIt) {
    TypeTable types;
    CHECK_EQUAL(types.name(types.intern({.kind = BuiltKind::interval, .element = Type::u8})), "Interval[u8]");
    CHECK_EQUAL(types.name(types.intern({.kind = BuiltKind::range, .element = Type::i64})), "Range[i64]");
    CHECK_EQUAL(types.name(Type::f32), "f32");
}
