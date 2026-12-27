#include "test.h"

#include "build_helpers.h"

// Structs and tuples holding lists, given back by functions (docs/design/returned-lists.md): handed to the caller
// whole, never copied. Every program runs on a checked heap, which finds a list never freed, freed twice, or read after
// it was freed. Messages: tests/messages/check/fail_returned_holders.car.

// Named and changed, its type written or not, taken apart, and with no name, freed after its line.
TEST(aFunctionGivesBackAValueHoldingLists) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolder", R"(Ship := struct
    id: i64
    points: List[i64]

makeShip(n: i64) :=
    ship := Ship(n, [])
    for i in 1 .. n do ship.points.append(i)
    return ship
written(n: i64) -> Ship := Ship(n, [n, n])
split(n: i64) :=
    small := []
    large := []
    for i in 1 .. n do
        if i < 3 then small.append(i)
        else large.append(i)
    return (small, large)
counted(n: i64) -> (List[i64], i64) :=
    xs := [n]
    return (xs, 1)

ship := makeShip(3)
ship.points.append(9)
print(ship, written(4))
small, large := split(5)
large.append(0)
print(small, large, counted(7))
pair := counted(2)
pair[0].append(5)
print(pair, makeShip(2).points, makeShip(4).points.len(), makeShip(3).points[1], makeShip(6).id)
points := makeShip(2).points
points.append(3)
print(points)
for x in written(8).points do print(x)
makeShip(3)
)"),
                R"(Ship(id = 3, points = [1, 2, 3, 9]) Ship(id = 4, points = [4, 4])
[1, 2] [3, 4, 5, 0] ([7], 1)
([2, 5], 1) [1, 2] 4 2 6
[1, 2, 3]
8
8
)");
}

// Put straight into a variable, a list, another struct or a place, in a loop and in branches.
TEST(aReturnedHolderIsKeptAnywhere) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderKept", R"(Ship := struct
    id: i64
    points: List[i64]
Fleet := struct
    flag: Ship
    ships: List[Ship]

make(n: i64) := Ship(n, [n, n])
gather(n: i64) :=
    fleet := Fleet(make(0), [])
    for i in 1 .. n do fleet.ships.append(make(i))
    return fleet

ship := make(1)
for n in 2 .. 3 do
    ship = make(n)
    ship.points.append(0)
print(ship)
fleet := gather(2)
fleet.flag = make(5)
fleet.ships[0] = make(6)
print(fleet.flag, fleet.ships)
fleet = gather(1)
print(fleet.flag, fleet.ships, gather(3).ships[2].points)
one := if ship.id > 9 then make(1) else make(2)
a, b := make(3), make(4)
a, b = b, a
print(one, a, b, if ship.id > 2 then make(7) else ship)
)"),
                R"(Ship(id = 3, points = [3, 3, 0])
Ship(id = 5, points = [5, 5]) [Ship(id = 6, points = [6, 6]), Ship(id = 2, points = [2, 2])]
Ship(id = 0, points = [0, 0]) [Ship(id = 1, points = [1, 1])] [3, 3]
Ship(id = 2, points = [2, 2]) Ship(id = 4, points = [4, 4]) Ship(id = 3, points = [3, 3]) Ship(id = 7, points = [7, 7])
)");
}

// Left early, from a loop over its very list and from branches; a struct in a struct; whatever else the function made
// is freed.
TEST(aFunctionGivesBackAHolderFromAnywhere) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderEarly", R"(Ship := struct
    id: i64
    points: List[i64]
Fleet := struct
    flag: Ship
    sizes: List[i64]

pick(n: i64) -> Ship :=
    ship := Ship(1, [1, 2, 3])
    other := Ship(2, [10, 20])
    for p in ship.points do
        if p == n then return ship
        for q in other.points do
            if q == n then return other
            if q == n + 1 then return Ship(p, [p, q])
    if n == 50 then
        third := ship
        third.points = [50]
        return third
    fleet := Fleet(Ship(3, [4]), [5])
    if n == 60 then return fleet.flag
    if n == 70 then return if ship.id > 0 then other else ship
    if n == 80 then return Ship(n, other.points)
    if n == 90 then return (ship, 1)[0]
    return ship.copy()
parts(n: i64) -> (List[i64], Ship) :=
    ship := Ship(1, [1])
    xs := [2, 3]
    if n == 0 then return (ship.points, Ship(0, xs))
    return (xs, ship)

for n in [2, 20, 19, 50, 60, 70, 80, 90, 100] do print(pick(n))
print(parts(0), parts(1))
)"),
                R"(Ship(id = 1, points = [1, 2, 3])
Ship(id = 2, points = [10, 20])
Ship(id = 1, points = [1, 20])
Ship(id = 1, points = [50])
Ship(id = 3, points = [4])
Ship(id = 2, points = [10, 20])
Ship(id = 80, points = [10, 20])
Ship(id = 1, points = [1, 2, 3])
Ship(id = 1, points = [1, 2, 3])
([1], Ship(id = 0, points = [2, 3])) ([2, 3], Ship(id = 1, points = [1]))
)");
}

// Written numbers, also in a list in a tuple, take the type another `return` gives, before it or after.
TEST(aReturnedTuplesListsTakeTheirTypeFromTheOtherReturns) {
    CHECK_EQUAL(outputAtEveryLimit("returnedTupleWaits", R"(numbers(n) :=
    if n == 0 then return ([1, 2], 3)
    if n == 1 then return ([0.5], 1)
    return ([7], 2.5)
rows(n) :=
    if n == 0 then return (1, [[1], [2, 3]])
    if n == 1 then return (2, [[0.5], []])
    return (3, [[4]])
points(n) :=
    if n == 0 then return ([(1, 2)], 0)
    return ([(0.5, n)], 1)
named(n: i64) :=
    if n == 0 then return ([1], 2)
    xs := [0.5]
    return (xs, n)
typed(n: i64) -> (List[f64], i64) :=
    if n == 0 then return ([1, 2], 3)
    return ([0.5], n)
again(n: i64) :=
    if n == 0 then return ([1], 2)
    xs, count := again(n - 1)
    xs.append(n)
    return (xs, count + 1)
narrow(n: i64) :=
    if n == 0 then return ([1, 2, 3], [[4, 5]])
    bytes: List[u8] = [200]
    nested: List[List[u8]] = [[7]]
    return (bytes, nested)

for n in 0 .. 2 do print(numbers(n), rows(n))
print(points(0), points(1), named(0), named(1), typed(0), typed(1), again(2))
print(narrow(0), narrow(1))
)"),
                R"(([1.0, 2.0], 3.0) (1, [[1.0], [2.0, 3.0]])
([0.5], 1.0) (2, [[0.5], []])
([7.0], 2.5) (3, [[4.0]])
([(1.0, 2)], 0) ([(0.5, 1)], 1) ([1.0], 2) ([0.5], 1) ([1.0, 2.0], 3) ([0.5], 1) ([1, 1, 2], 4)
([1, 2, 3], [[4, 5]]) ([200], [[7]])
)");
}

// An empty `Stack()` takes the type another `return` gives, as `[]` does.
TEST(aReturnedEmptyStructTakesItsTypeFromTheOtherReturns) {
    CHECK_EQUAL(outputAtEveryLimit("returnedStructWaits", R"(Stack[T] := struct
    items: List[T] = []
Pair[T] := struct
    a: T
    b: T

stack(n) :=
    if n == 0 then return Stack()
    if n == 1 then return Stack([])
    s := Stack()
    if n == 2 then return s
    s.items.append(1.5)
    return s
late(n) :=
    if n > 0 then return Stack([n])
    return Stack()
asked(n: i64) -> Stack[f64] :=
    s := Stack()
    if n == 0 then return s
    if n == 1 then return Stack()
    return Stack([1, 2])
both(n: i64) :=
    if n == 0 then return Pair([1], [2])
    return Pair([0.5], [3])
down(n: i64) :=
    if n == 0 then return Stack()
    rest := down(n - 1)
    rest.items.append(n)
    return rest
inTuple(n: i64) :=
    s := Stack()
    if n == 0 then return (s, 1)
    return (Stack([1.5]), 2.5)
laterInTuple(n: i64) :=
    s := Stack()
    if n == 0 then return (s, 1)
    s.items.append(0.5)
    return (s, 2)
typedAfter(n: i64) :=
    s := Stack()
    if n == 0 then return (s, 1)
    pair := (Stack([n]), n)
    return pair
first(n: i64) :=
    s := Stack()
    if n == 0 then return s
    s.items.append(n)
    return second(n - 1)
second(n: i64) :=
    if n < 1 then return Stack([9])
    rest := first(n - 1)
    rest.items.append(n)
    return rest
narrow(n: i64) :=
    if n == 0 then return Stack()
    byte: u8 = 200
    if n == 1 then return Stack([byte, 7])
    return Stack([byte])

for n in 0 .. 3 do print(stack(n))
print(late(0), late(3), asked(0), asked(1), asked(2))
s := stack(0)
s.items.append(2)
print(s, both(0), both(1))
print(down(0), down(3), inTuple(0), inTuple(1))
print(laterInTuple(0), laterInTuple(1), typedAfter(0), typedAfter(5), first(0), first(3))
bytes := narrow(0)
bytes.items.append(250)
print(bytes, narrow(1), narrow(2))
)"),
                R"(Stack(items = [])
Stack(items = [])
Stack(items = [])
Stack(items = [1.5])
Stack(items = []) Stack(items = [3]) Stack(items = []) Stack(items = []) Stack(items = [1.0, 2.0])
Stack(items = [2.0]) Pair(a = [1.0], b = [2.0]) Pair(a = [0.5], b = [3.0])
Stack(items = []) Stack(items = [1, 2, 3]) (Stack(items = []), 1.0) (Stack(items = [1.5]), 2.5)
(Stack(items = []), 1) (Stack(items = [0.5]), 2) (Stack(items = []), 1) (Stack(items = [5]), 5) Stack(items = []) Stack(items = [9, 2])
Stack(items = [250]) Stack(items = [200, 7]) Stack(items = [200])
)");
}

// Calling itself, as a method, an operator, with a blank, through an interface, and from a function given as a value.
TEST(methodsOperatorsAndBlanksGiveBackHolders) {
    CHECK_EQUAL(outputAtEveryLimit("returnedHolderKinds", R"(Ship := struct
    id: i64
    points: List[i64] = []

    doubled(self) :=
        found := Ship(self.id)
        for p in self.points do found.points.append(2 * p)
        return found
    taken(mut self) -> Ship :=
        old := Ship(0, [0])
        old, self = self, old
        return old
Poly := struct
    terms: List[f64]

(a: Poly) + (b: Poly) :=
    sum := a.copy()
    for i in 0 ..< b.terms.len() do sum.terms[i] += b.terms[i]
    return sum
HasTwin := interface
    twin(self) -> Ship
Dock := struct
    n: i64
    twin(self) -> Ship := Ship(self.n, [self.n])
Stack[T] := struct
    items: List[T] = []
    pushed(self, x: T) :=
        next := self.copy()
        next.items.append(x)
        return next

down(n: i64) -> Ship :=
    if n == 0 then return Ship(0)
    rest := down(n - 1)
    rest.points.append(n)
    return rest
again(n: i64) :=
    if n == 0 then return Ship(0)
    rest := again(n - 1)
    rest.id += n
    return rest
stackOf[T](x: T, n: i64) -> Stack[T] :=
    s := Stack()
    for i in 1 .. n do s.items.append(x)
    return s
show(x: HasTwin) := print(x.twin(), x.twin().points[0])
apply(f, x) := f(x)

ship := Ship(1, [3, 4])
print(ship.doubled(), ship.doubled().doubled().points)
print(ship.taken(), ship)
print(Poly([1.0, 2.0]) + Poly([0.5, 0.5]) + Poly([1.0, 1.0]))
print(down(3), again(3))
print(stackOf(0.5, 2), stackOf(true, 1), Stack([1]).pushed(2).pushed(3))
show(Dock(5))
print(apply(down, 2), apply(n => Ship(n, [n]), 4))
)"),
                R"(Ship(id = 1, points = [6, 8]) [12, 16]
Ship(id = 1, points = [3, 4]) Ship(id = 0, points = [0])
Poly(terms = [2.5, 3.5])
Ship(id = 0, points = [1, 2, 3]) Ship(id = 6, points = [])
Stack(items = [0.5, 0.5]) Stack(items = [true]) Stack(items = [1, 2, 3])
Ship(id = 5, points = [5]) 5
Ship(id = 0, points = [1, 2]) Ship(id = 4, points = [4])
)");
}
