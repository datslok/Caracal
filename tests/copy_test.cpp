#include "test.h"

#include "build_helpers.h"

// `.copy()` on every value (docs/design/plain-names.md): a small one and a `T` as well as a list, so a function for any
// type can ask for the old value. Lists' own copies: list_move_test.cpp, list_in_struct_test.cpp.

TEST(copyOfASmallStructIsTheOldValue) {
    CHECK_EQUAL(outputAtEveryLimit("copySmallStruct", R"(Spot := struct
    x: i64
    y: f64

Ship := struct
    fuel: i64
    at: Spot

ships := [Ship(1, Spot(2, 0.5)), Ship(3, Spot(4, 1.5))]
first := ships[0].copy()
at := ships[1].at.copy()
pair := (1, 2.5)
kept := pair.copy()
ships[0].fuel = 99
ships[1].at.x = 50
pair[0] = 7
print(first, at, kept)
print(ships[0].fuel, ships[1].at.x, pair[0])
again := first.copy()
again.fuel = 8
print(first.fuel, again.fuel, Ship(5, at).copy().fuel)
for ship in ships do
    old := ship.copy()
    print(old.fuel)
)"),
                R"(Ship(fuel = 1, at = Spot(x = 2, y = 0.5)) Spot(x = 4, y = 1.5) (1, 2.5)
99 50 7
1 8 5
99
3
)");
}

// The testers' `remember`: with `.copy()` it gives the old first whatever a `T` is.
TEST(copyOfABlankIsTheOldValueForEveryType) {
    CHECK_EQUAL(outputAtEveryLimit("copyBlank", R"(Ship := struct
    fuel: i64

Crewed := struct
    fuel: i64
    crew: List[i64]

remember[T](mut xs: List[T]) :=
    first := xs[0].copy()
    xs[0], xs[1] = xs[1], xs[0]
    print(first, xs[0])

twice[T](x: T) -> List[T] := [x.copy(), x.copy()]

numbers := [1, 2]
remember(numbers)
halves := [0.5, 1.5]
remember(halves)
flags := [true, false]
remember(flags)
pairs := [(1, 2.5), (3, 4.5)]
remember(pairs)
ships := [Ship(1), Ship(2)]
remember(ships)
rows := [[1], [2]]
remember(rows)
crewed := [Crewed(1, [7]), Crewed(2, [8])]
remember(crewed)
row := [1, 2]
both := twice(row)
both[0][0] = 9
print(both, row, twice(3), twice(Ship(4)))
)"),
                R"(1 2
0.5 1.5
true false
(1, 2.5) (3, 4.5)
Ship(fuel = 1) Ship(fuel = 2)
[1] [2]
Crewed(fuel = 1, crew = [7]) Crewed(fuel = 2, crew = [8])
[[9, 2], [1, 2]] [1, 2] [3, 3] [Ship(fuel = 4), Ship(fuel = 4)]
)");
}

// A copy is taken where it is written, before a later argument changes the value.
TEST(copyIsTakenWhereItIsWritten) {
    CHECK_EQUAL(outputAtEveryLimit("copyWhereWritten", R"(Ship := struct
    fuel: i64

burn(mut ship: Ship) -> i64 :=
    ship.fuel -= 1
    return ship.fuel

show(ship: Ship, left: i64) := print(ship.fuel, left)

ship := Ship(10)
show(ship.copy(), burn(ship))
n := 4
old := n.copy()
n = 5
print(old, n)
)"),
                R"(10 9
4 5
)");
}

// A field or method of the struct's own called `copy` is found first, in a function for any type too.
TEST(copyOfTheStructsOwnIsFoundFirst) {
    CHECK_EQUAL(outputAtEveryLimit("copyOwn", R"(Page := struct
    copy: i64

Ship := struct
    fuel: i64

    copy(self) -> Ship := Ship(self.fuel + 100)

again[T](x: T) -> T := x.copy()

print(Page(3).copy, Ship(1).copy(), again(Ship(2)))
)"),
                R"(3 Ship(fuel = 101) Ship(fuel = 102)
)");
}

// Among the other rules: an `if`'s branches, a function calling itself, a `check`, a type settled late, a function as a
// value, a struct too large for registers.
TEST(copyOfAnythingAmongTheOtherRules) {
    CHECK_EQUAL(outputAtEveryLimit("copyAmongRules", R"(HasArea := interface
    area(self) -> f64

Square := struct
    side: f64

    area(self) := self.side^2

Pair[T] := struct
    a: T
    b: T

Even := struct
    n: i64

    check (n % 2) == 0

Wide := struct
    a: i64
    b: i64
    c: i64
    d: i64
    e: i64
    f: i64
    g: i64
    h: i64
    i: i64

first[T](xs: List[T]) := xs[0].copy()
keepArea[T: HasArea](x: T) -> T := x.copy()
unnamed(x) := x.copy()
pick[T](c: bool, x: T, y: T) -> T := if c then x.copy() else y.copy()
deep[T](x: T, n: i64) -> T := if n == 0 then x.copy() else deep(x.copy(), n - 1)
apply(f: f64 -> f64) := f.copy()(1.0)

rows := [[1], [2]]
one := first(rows)
rows[0].append(5)
one.append(7)
print(one, rows, first([3, 4]))
print(keepArea(Square(2)).area(), unnamed(3), unnamed([1, 2]), unnamed((1, true)))
print(pick(true, 1, 2), pick(false, [1], [2]), deep([4], 3), deep(2.5, 3))
p := Pair(3, 1)
q := p.copy()
q.a = 9
print(p, q, Pair(1, 2).copy())
e := Even(2).copy()
e.n = 4
print(e, 3 in (0 .. 5).copy(), apply(a => a + 1))
early := []
early.append(1)
y := early[0].copy()
early[0] = 6
print(y, early)
wides := [Wide(1, 2, 3, 4, 5, 6, 7, 8, 9)]
wide := wides[0].copy()
wides[0].i = 0
print(wide.i, wides[0].i)
)"),
                R"([1, 7] [[1, 5], [2]] 3
4.0 3 [1, 2] (1, true)
1 [2] [4] 2.5
Pair(a = 3, b = 1) Pair(a = 9, b = 1) Pair(a = 1, b = 2)
Even(n = 4) true 2.0
1 [6]
9 0
)");
}

// A changed copy that nobody reads is no slip: its line says it is a copy, small or big.
TEST(copyChangedAndNeverReadWarnsOfNothing) {
    CHECK_EQUAL(outputAtEveryLimit("copyNeverRead", R"(Ship := struct
    fuel: i64

ships := [Ship(1)]
own := ships[0].copy()
own.fuel = 3
print(ships)
)"),
                "[Ship(fuel = 1)]\n");
}
