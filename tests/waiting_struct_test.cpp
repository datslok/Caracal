#include "test.h"

#include "build_helpers.h"

// A struct whose blank nothing says yet, `s := Stack()`, waiting for the first use that says it (the user's choices,
// docs/design/lists.md). Every program runs on a checked heap. Messages: tests/messages/check/fail_waiting_structs.car.

namespace {

const std::string stack = R"(Stack[T] := struct
    items: List[T] = []

    push(self: mut, x: T) := self.items.append(x)
    both(self: mut, x: T, y: T) :=
        self.push(x)
        self.push(y)
    size(self) := len(self.items)
    isEmpty(self) -> bool := self.size() == 0
    top(self) := self.items[last]
    empty(self: mut, room: i64 = 4) :=
        self.items.clear()
        self.items.reserve(room)

Table[K, V] := struct
    keys: List[K] = []
    values: List[V] = []

    add(self: mut, key: K, value: V) :=
        self.keys.append(key)
        self.values.append(value)
    size(self) := len(self.keys)

)";

} // namespace

TEST(waitingStructTakesItsTypeFromAMethod) {
    CHECK_EQUAL(outputAtEveryLimit("waitingStructMethod", stack + R"(s := Stack()
s.push(1.5)
s.push(2)
print(s, s.top())
w := Stack([])
w.push(3)
print(w)
two := Stack()
two.both(1, 2.5)
print(two)
flags := Stack()
flags.push(true)
print(flags)
rows := Stack()
rows.items.append([1, 2])
rows.items[0].append(3)
print(rows)
t := Table()
t.add(1, 0.5)
print(t)
half := Table([7])
half.values.append(0.5)
print(half)
)"),
                R"(Stack(items = [1.5, 2.0]) 2.0
Stack(items = [3])
Stack(items = [1.0, 2.5])
Stack(items = [true])
Stack(items = [[1, 2, 3]])
Table(keys = [1], values = [0.5])
Table(keys = [7], values = [0.5])
)");
}

// The user's loop: the size is read before anything says what the stack holds.
TEST(waitingStructIsUsedBeforeItsTypeIsKnown) {
    CHECK_EQUAL(outputAtEveryLimit("waitingStructEarly", stack + R"(s := Stack()
while s.size() < 3 do
    s.push(1.5)
print(s)
e := Stack()
print(e, e.size(), e.isEmpty(), len(e.items))
e.empty()
e.empty(8)
e.items.reserve(2)
c := e.copy()
e.push(1)
c.push(2)
print(e, c)
t := Table()
t.keys.append(1)
print(t.size(), t)
t.values.append(true)
print(t)
)"),
                R"(Stack(items = [1.5, 1.5, 1.5])
Stack(items = []) 0 true 0
Stack(items = [1]) Stack(items = [2])
1 Table(keys = [1], values = [])
Table(keys = [1], values = [true])
)");
}

TEST(waitingStructTakesItsTypeElsewhere) {
    CHECK_EQUAL(outputAtEveryLimit("waitingStructElsewhere", stack + R"(Room := struct
    heights: Stack[f64]

tell(s: Stack[f64]) := print(s, s.size())
fill(s: mut Stack[u8]) := s.push(200)
put[T](s: mut Stack[T], x: T) := s.push(x)

a := Stack()
a.items.append(1.5)
a.push(1)
print(a)
b := Stack()
b.items = [0.5]
print(b)
c := Stack()
c = Stack([2.5])
print(c)
d := Stack()
tell(d)
d.push(1)
tell(d)
e := Stack()
fill(e)
print(e)
f := Stack()
put(f, 2.5)
print(f)
g := Stack()
h := g
h.push(4)
print(h)
i := Stack()
print(Room(i))
j := Stack()
k: Stack[f64] = j
k.push(1)
print(k)
m := Stack()
m = a
print(m)
)"),
                R"(Stack(items = [1.5, 1.0])
Stack(items = [0.5])
Stack(items = [2.5])
Stack(items = []) 0
Stack(items = [1.0]) 1
Stack(items = [200])
Stack(items = [2.5])
Stack(items = [4])
Room(heights = Stack(items = []))
Stack(items = [1.0])
Stack(items = [1.5, 1.0])
)");
}

// The list moved in waits with the struct.
TEST(waitingListMovedIntoAStruct) {
    CHECK_EQUAL(outputAtEveryLimit("waitingListInStruct", stack + R"(xs := []
xs.reserve(5)
s := Stack(xs)
s.push(1.5)
xs = [2]
print(s, xs)
ys := []
late: Stack[f64] = Stack(ys)
late.push(1)
print(late)
zs := [1, 2]
w := Stack(zs)
w.push(3)
print(w)
)"),
                R"(Stack(items = [1.5]) [2.0]
Stack(items = [1.0])
Stack(items = [1, 2, 3])
)");
}

TEST(waitingStructInBranchesAndFunctions) {
    CHECK_EQUAL(outputAtEveryLimit("waitingStructBranches", stack + R"(pick(n: i64) :=
    if n == 0 then
        s := Stack()
    elif n == 1 then
        s := Stack()
        s.empty()
    else
        s := Stack([0.5])
    s.push(1)
    print(s, s.size())

gather[T](x: T, n: i64) :=
    s := Stack()
    while s.size() < n do
        s.push(x)
    print(s)

both(n: i64) :=
    if n == 0 then
        s := Stack()
    else
        s := Stack()
    print(s.size())
    s.push(true)
    print(s)

pick(0)
pick(1)
pick(2)
gather(1.5, 2)
gather(true, 1)
both(0)
both(1)
for n in 0 ..< 2 do
    s := Stack()
    if n == 1 then
        s.push(2.5)
    print(s)
)"),
                R"(Stack(items = [1.0]) 1
Stack(items = [1.0]) 1
Stack(items = [0.5, 1.0]) 2
Stack(items = [1.5, 1.5])
Stack(items = [true])
0
Stack(items = [true])
0
Stack(items = [true])
Stack(items = [])
Stack(items = [2.5])
)");
}

// Its defaults and checks run where it is written, not where its type is said.
TEST(waitingStructIsMadeWhereItIsWritten) {
    CHECK_EQUAL(outputAtEveryLimit("waitingStructMade", R"(loud() -> i64 :=
    print(7)
    return 3

Bag[T] := struct
    items: List[T] = []
    most: i64 = loud()
    check len(items) <= most

    push(self: mut, x: T) := self.items.append(x)
    size(self) := len(self.items)
    lower(self: mut) := self.most -= 1

b := Bag()
print(8)
b.lower()
print(b.size())
b.push(0.5)
print(b)
)"),
                R"(7
8
0
Bag(items = [0.5], most = 2)
)");
    const ProgramRun run = buildAndRun("waitingStructCheck", R"(Bag[T] := struct
    items: List[T] = []
    most: i64 = 1
    check most > 0

    push(self: mut, x: T) := self.items.append(x)
    lower(self: mut) := self.most -= 1

b := Bag()
b.lower()
print(1)
b.push(0.5)
)");
    // Stopped by the change itself, before the type is known.
    CHECK_EQUAL(run.output, "");
    CHECK(run.errors.find("check failed: most > 0") != std::string::npos);
}

// What `T` must fit, a method's own `T` left to another argument, and a helper called with the same types before and
// after: what is checked early, for any `T`, is none of the program's.
TEST(waitingStructWithConditionsAndHelpers) {
    CHECK_EQUAL(outputAtEveryLimit("waitingStructConditions", R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Sum[T: Adds] := struct
    items: List[T] = []

    push(self: mut, x: T) := self.items.append(x)
    size(self) -> i64 := len(self.items)
    total(self) -> T :=
        sum := self.items[0]
        for i in 1 ..< len(self.items) do
            sum = sum + self.items[i]
        return sum

Stack[T] := struct
    items: List[T] = []

    push(self: mut, x: T) := self.items.append(x)
    size(self) := len(self.items)
    twice(self) := 2 * helper(self.size())
    total(self) -> T where T: Adds := self.items[0] + self.items[last]
    grown(self: mut, x: T, n) :=
        for i in 0 ..< n do
            self.push(x)
        return self.size()

helper(n) := n + 1


s := Sum()
print(s.size())
s.push(1.5)
s.push(2)
print(s.total())

t := Stack()
print(t.twice(), helper(3), helper(2.5))
print(t.grown(1.5, 2))
print(t.total(), t.twice())
t.items[0] = 4
print(t)

a := Stack()
b := Stack()
n := 1
a.items, n = [1], 2
print(a, n)
a, b = b, a
print(a, b)

rows := []
r := Stack()
rows.append(r)
rows[0].push(true)
print(rows)

for i in 0 ..< 2 do
    w := Stack()
    while w.size() < 2 do
        if w.size() == 1 then
            w.push(2)
        else
            w.push(i)
    print(w)
)"),
                R"(0
3.5
2 4 3.5
2
3.0 6
Stack(items = [4.0, 1.5])
Stack(items = [1]) 2
Stack(items = []) Stack(items = [1])
[Stack(items = [true])]
Stack(items = [0, 2])
Stack(items = [1, 2])
)");
}
