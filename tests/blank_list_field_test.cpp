#include "test.h"

#include "build_helpers.h"

// A struct's field that is a list of its blank's type, `items: List[T]` in `Stack[T]` (docs/design/lists.md). Every
// program runs on a checked heap, which finds a list never freed, freed twice, or read after it was freed. Messages:
// tests/messages/check/fail_blank_list_fields.car.

namespace {

const std::string stack = R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType

Pair[T] := struct
    first: T
    second: T

Stack[T] := struct
    items: List[T] = []

    push(mut self, x: T) := self.items.append(x)
    size(self) := self.items.len()
    top(self) := self.items[last]
    total(self) -> T where T: Adds :=
        sum := self.items[0]
        for i in 1 ..< self.items.len() do
            sum = sum + self.items[i]
        return sum

)";

} // namespace

// The list given says what `T` is, as from a call's arguments.
TEST(blankListFieldSaysWhatTIs) {
    CHECK_EQUAL(outputAtEveryLimit("blankListFieldFound", stack + R"(s := Stack([1, 2])
s.push(3)
print(s, s.size(), s.top(), s.total())
halves := Stack([0.5, 1])
halves.push(2)
print(halves, halves.total())
flags := Stack([true])
flags.push(false)
print(flags, flags.top())
points := Stack([(0, 1.5), (1.5, 0)])
points.push((2, 3))
print(points.items)
names := [7, 8]
moved := Stack(names)
moved.items[0] = 9
print(moved, Stack(items = [4]))
)"),
                R"(Stack(items = [1, 2, 3]) 3 3 6
Stack(items = [0.5, 1.0, 2.0]) 3.5
Stack(items = [true, false]) false
[(0.0, 1.5), (1.5, 0.0), (2.0, 3.0)]
Stack(items = [9, 8]) Stack(items = [4])
)");
}

// Its kind written, before the brackets or at the name, says it where the list is empty or left out.
TEST(blankListFieldWithItsKindWritten) {
    CHECK_EQUAL(outputAtEveryLimit("blankListFieldWritten", stack + R"(Room := struct
    id: i64
    heights: Stack[f64] = Stack()

tell(s: Stack[f64]) := print(s, s.size())

a := Stack[f64]()
a.push(0)
a.push(2.5)
b: Stack[f64] = Stack()
b.push(1)
c: Stack[u8] = Stack([])
c.push(200)
d: Stack[f64] = Stack([1, 2])
print(a, b, c, d)
tell(Stack())
tell(Stack([]))
tell(Stack([3]))
a = Stack()
print(a)
a = Stack([4])
print(a)
room := Room(1)
room.heights.push(5)
print(room, Room(2, Stack([6])), Room(3, Stack()))
rows: Stack[List[i64]] = Stack([[]])
rows.items[0].append(1)
print(rows)
)"),
                R"(Stack(items = [0.0, 2.5]) Stack(items = [1.0]) Stack(items = [200]) Stack(items = [1.0, 2.0])
Stack(items = []) 0
Stack(items = []) 0
Stack(items = [3.0]) 1
Stack(items = [])
Stack(items = [4.0])
Room(id = 1, heights = Stack(items = [5.0])) Room(id = 2, heights = Stack(items = [6.0])) Room(id = 3, heights = Stack(items = []))
Stack(items = [[1]])
)");
}

// The list beside other fields, inside other types, and of what holds the `T`.
TEST(blankListFieldInsideOtherTypes) {
    CHECK_EQUAL(outputAtEveryLimit("blankListFieldInside", stack + R"(Table[K, V] := struct
    keys: List[K]
    values: List[V] = []

    add(mut self, key: K, value: V) :=
        self.keys.append(key)
        self.values.append(value)

Queue[T] := struct
    first: T
    rest: List[T] = []

Deep[T] := struct
    rows: List[List[T]]
    counted: (List[T], i64)
    pairs: List[Pair[T]] = []

t: Table[i64, f64] = Table([])
t.add(1, 0.5)
t.add(2, 4)
print(t)
print(Table([1], [true]), Table([0.5], [(1, 2)]))
q := Queue(2.5)
q.rest.append(1)
print(q, Queue(1, [0.5]), Queue(1))
d := Deep([[1, 2], []], ([4], 0))
d.pairs.append(Pair(3, 4))
d.counted[0].append(5)
print(d.rows, d.pairs, d.counted)
print(Deep([[]], ([1], 2), [Pair(0.5, 1)]).rows, Deep([[]], ([0.5], 1)).counted)
)"),
                R"(Table(keys = [1, 2], values = [0.5, 4.0])
Table(keys = [1], values = [true]) Table(keys = [0.5], values = [(1, 2)])
Queue(first = 2.5, rest = [1.0]) Queue(first = 1.0, rest = [0.5]) Queue(first = 1, rest = [])
[[1, 2], []] [Pair(first = 3, second = 4)] ([4, 5], 0)
[[]] ([0.5], 1)
)");
}

// Copied, moved, handed to functions, and held by lists, as any struct holding a list.
TEST(blankListFieldCopiedMovedAndHandedOn) {
    CHECK_EQUAL(outputAtEveryLimit("blankListFieldHandedOn", stack + R"(size(s: Stack) := s.size()
fill[T](mut s: Stack[T], x: T, n: i64) :=
    for i in 0 ..< n do
        s.push(x)
join[T](mut s: Stack[T], xs: List[T]) :=
    for x in xs do
        s.push(x)
both[T](a: Stack[T], b: Stack[T]) := a.size() + b.size()
(s: Stack[f64]) * (k: f64) := s.items[0] * k
[T: Adds](s: Stack[T]) + (x: T) := s.top() + x

s := Stack([1, 2])
t := s.copy()
fill(s, 7, 2)
join(s, t.items)
print(s, t, size(s), both(s, t), both(s, Stack()), both(Stack([]), Stack([0.5])))
u := t
u.push(5)
print(u, u + 1, Stack([1.5]) * 2)
many := [Stack([1]), Stack([2, 3])]
many.append(Stack())
many.append(u)
many[2].push(8)
for one in mut many do
    one.push(0)
print(many)
list := many[0].copy().items
picked := if many.len() > 3 then many[1] else many[0]
print(list, picked.size())
s.items = [4]
print(s)
)"),
                R"(Stack(items = [1, 2, 7, 7, 1, 2]) Stack(items = [1, 2]) 6 8 6 1
Stack(items = [1, 2, 5]) 6 3.0
[
    Stack(items = [1, 0]),
    Stack(items = [2, 3, 0]),
    Stack(items = [8, 0]),
    Stack(items = [1, 2, 5, 0])
]
[1, 0] 3
Stack(items = [4])
)");
}

// A struct's `check` runs for each kind, an empty one too; a promise is checked for every kind.
TEST(blankListFieldWithChecksAndPromises) {
    CHECK_EQUAL(outputAtEveryLimit("blankListFieldChecks", stack + R"(Sized := interface
    size(self) -> i64

Few[T] := struct
    implements Sized
    items: List[T] = []
    most: i64 = 3
    check items.len() <= most

    size(self) -> i64 := self.items.len()

tell(s: Sized) := print(s.size())

tell(Few([1, 2]))
tell(Few[bool]())
few: Few[f64] = Few(most = 1)
few.items.append(1)
tell(few)
print(few)
)"),
                R"(2
0
1
Few(items = [1.0], most = 1)
)");
}
