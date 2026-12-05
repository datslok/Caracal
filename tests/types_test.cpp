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
    const base::Interner names;
    CHECK_EQUAL(types.name(types.intern({.kind = BuiltKind::interval, .element = Type::u8}), names), "Interval[u8]");
    CHECK_EQUAL(types.name(types.intern({.kind = BuiltKind::range, .element = Type::i64}), names), "Range[i64]");
    CHECK_EQUAL(types.name(Type::f32, names), "f32");
}

// A tuple is its parts in brackets, each name before its type as a parameter's (docs/design/functions.md).
TEST(aTupleTypeIsNamedByItsParts) {
    TypeTable types;
    base::Interner names;
    const Type pair = types.intern({.kind = BuiltKind::tuple, .parts = {Type::i64, Type::f64}});
    CHECK_EQUAL(types.name(pair, names), "(i64, f64)");
    const Type named = types.intern(
        {.kind = BuiltKind::tuple, .parts = {Type::f64, pair}, .names = {names.intern("low"), names.intern("rest")}});
    CHECK_EQUAL(types.name(named, names), "(low: f64, rest: (i64, f64))");
    CHECK_EQUAL(types.name(Type::boolean, names), "true or false");
}

// One shape is one type, asked for again or not; names, and their order, make another (the user's rule).
TEST(aTupleShapeIsOneType) {
    TypeTable types;
    base::Interner names;
    const base::NameId x = names.intern("x");
    const base::NameId y = names.intern("y");
    const Type xy = types.intern({.kind = BuiltKind::tuple, .parts = {Type::f64, Type::f64}, .names = {x, y}});
    CHECK(types.intern({.kind = BuiltKind::tuple, .parts = {Type::f64, Type::f64}, .names = {x, y}}) == xy);
    CHECK(types.intern({.kind = BuiltKind::tuple, .parts = {Type::f64, Type::f64}, .names = {y, x}}) != xy);
    CHECK(types.intern({.kind = BuiltKind::tuple, .parts = {Type::f64, Type::f64}}) != xy);
    CHECK(types.intern({.kind = BuiltKind::tuple, .parts = {Type::f64, Type::f64, Type::f64}}) != xy);
    CHECK(types.isTuple(xy));
    CHECK(!types.isTuple(types.intern({.kind = BuiltKind::interval, .element = Type::f64})));
}
