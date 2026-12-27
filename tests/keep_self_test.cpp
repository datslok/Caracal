#include "test.h"

#include "build_helpers.h"

// `keep self` on a method, `ship.scrap()`: the method takes over what it is called on (docs/design/parameters.md).
// Every program runs on a checked heap, which finds a list never freed, freed twice, or read after it was freed.
// Messages: tests/messages/check/fail_keep_stored.car, fail_keep_moves.car and fail_keep_interfaces.car.

// Looked at, changed with no `mut`, its list given back, handed on to a list, or only freed; on a variable, on a value
// with no name, and from another such method.
TEST(aMethodUsesUpItsOwnValue) {
    CHECK_EQUAL(outputAtEveryLimit("keepSelfUsesUp", R"(Ship := struct
    fuel: f64
    points: List[f64]
    scrap(keep self) -> List[f64] :=
        print(self.fuel)
        self.points.append(3.5)
        return self.points
    dock(keep self, mut fleet: List[Ship]) := fleet.append(self)
    burn(keep self) := print(self.points.len())
    sink(keep self) := self.burn()

ship := Ship(10.0, [1.5, 2.5])
parts := ship.scrap()
print(parts)
fleet: List[Ship] = []
other := Ship(5.0, [4.5])
other.dock(fleet)
Ship(6.0, []).dock(fleet)
print(fleet)
Ship(1.0, [7.5, 8.5]).burn()
spare := Ship(2.0, [9.5])
spare.sink()
)"),
                R"(10.0
[1.5, 2.5, 3.5]
[Ship(fuel = 5.0, points = [4.5]), Ship(fuel = 6.0, points = [])]
2
1
)");
}

// Used up in one branch or round only, then given a new value; a copy used up while the original stays.
TEST(aShipUsedUpOnSomePaths) {
    CHECK_EQUAL(outputAtEveryLimit("keepSelfSomePaths", R"(Ship := struct
    points: List[f64]
    scrap(keep self) -> List[f64] := self.points

f(n: i64) :=
    ship := Ship([1.5])
    parts: List[f64] = []
    if n > 1 then parts = ship.scrap()
    print(parts)
    for i in 0 ..< n do
        ship = Ship([2.5, 3.5])
        parts = ship.scrap()
    print(parts)
    kept := Ship([4.5])
    print(kept.copy().scrap())
    print(kept)

f(1)
f(2)
)"),
                R"([]
[2.5, 3.5]
[4.5]
Ship(points = [4.5])
[1.5]
[2.5, 3.5]
[4.5]
Ship(points = [4.5])
)");
}

// Asked for by an interface, met by a method that keeps or only looks; through a blank, a kept interface parameter,
// and a struct with a blank.
TEST(anInterfaceAsksForKeepSelf) {
    CHECK_EQUAL(outputAtEveryLimit("keepSelfInterfaces", R"(Ends := interface
    end(keep self) -> i64
Ship := struct
    implements Ends
    points: List[f64]
    end(keep self) -> i64 := self.points.len()
Raft := struct
    implements Ends
    n: i64
    end(self) -> i64 := self.n
Box[T] := struct
    items: List[T]
    open(keep self) -> List[T] := self.items

finish[T: Ends](keep a: T) -> i64 := a.end()
close(keep a: Ends) -> i64 := a.end()

print(finish(Ship([1.5, 2.5])))
print(finish(Raft(4)))
print(close(Ship([3.5])))
raft := Raft(5)
print(close(raft))
print(raft)
box := Box([[1], [2, 3]])
print(box.open())
)"),
                R"(2
4
1
5
Raft(n = 5)
[[1], [2, 3]]
)");
}
