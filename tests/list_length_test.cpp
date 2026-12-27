#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

// `xs.len()`, how many elements a list or slice has, with a dot as a type's own (the user's rule,
// docs/design/calls.md). Messages: tests/messages/check/fail_list_length.car.

TEST(aListTellsItsLength) {
    CHECK_EQUAL(outputAtEveryLimit("listLength", R"(xs := [1.5, 2.5, 4.0]
print(xs.len(), xs[0 .. 1].len(), xs[3 ..].len(), [1, 2].len())
xs.append(8.0)
print(xs.len(), xs[xs.len() - 1], xs.copy().len())
row(n: i64) := [n, n]
print(row(2).len(), row(2)[0 .. 0].len(), (if xs[0] > 1 then xs else [4.0]).len())
for i in 0 ..< xs.len() do
    print(i, xs[i])
none: List[i64] = []
print(none.len(), none.len() == 0 or none < [1])
)"),
                R"(3 2 0 2
4 8.0 4
2 1 4
0 1.5
1 2.5
2 4.0
3 8.0
0 true
)");
}

TEST(aLengthIsAskedInsideListsStructsAndTuples) {
    CHECK_EQUAL(outputAtEveryLimit("listLengthInside", R"(Stack := struct
    items: List[i64]

    size(self) := self.items.len()
    len(self) := self.items.len() + 100

grid := [[1, 2, 3], [4]]
s := Stack([7, 8])
t := (1, [5, 6, 7])
print(grid.len(), grid[0].len(), grid[last].len(), s.items.len(), s.size(), s.len(), t[1].len())
longest(rows: List[List[i64]]) -> i64 :=
    most := 0
    for row in rows do
        if row.len() > most then most = row.len()
    return most
print(longest(grid))
grow(mut xs: List[i64]) := xs.append(xs.len())
grow(grid[1])
print(grid)
)"),
                R"(2 3 1 2 2 102 3
3
[[1, 2, 3], [4, 1]]
)");
}

// Asking says nothing of what the list holds, so one still waiting for its type goes on waiting.
TEST(askingItsLengthLeavesAListWaiting) {
    CHECK_EQUAL(outputAtEveryLimit("listLengthWaiting", R"(xs := []
print(xs.len())
while xs.len() < 2 do
    xs.append(1.5)
ns := [0, 0]
print(ns.len())
ns.append(2.5)
print(xs, ns)
)"),
                R"(0
2
[1.5, 1.5] [0.0, 0.0, 2.5]
)");
}

// No name is taken: `len` is anyone's.
TEST(lenIsAFreeName) {
    CHECK_EQUAL(outputAtEveryLimit("listLengthName", R"(len := 3
xs := [1, 2]
print(len, xs.len())
)"),
                "3 2\n");
    CHECK_EQUAL(outputAtEveryLimit("listLengthFunction", R"(len(x: i64) := x + 1
print(len(3), [1, 2].len())
)"),
                "4 2\n");
}

// A look only: it neither moves the list nor counts as a change under another name for it.
TEST(askingALengthChangesNothing) {
    CHECK_EQUAL(outputAtEveryLimit("listLengthLooks", R"(grid := [[1, 2], [3]]
first := grid[0]
n := grid[0].len() + grid.len()
print(first, n)
for x in grid[0] do
    print(x, grid[0].len())
given := grid
print(given.len())
)"),
                R"([1, 2] 4
1 2
2 2
2
)");
}
