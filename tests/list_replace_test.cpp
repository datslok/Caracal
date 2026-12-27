#include "test.h"

#include "build_helpers.h"

#include <string>

// `a = b` hands a variable another list, the one it held freed after its last use (docs/design/memory.md). Every
// program runs on a checked heap, which finds a list never freed, freed twice, or read after it was freed. Where the
// frees go: tests/list_freeing_test.cpp. Messages: tests/messages/check/fail_replaced_lists.car.

namespace {

std::string cleanOutput(const std::string& testName, const std::string& source) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    return run.output;
}

} // namespace

TEST(aListVariableTakesAnotherList) {
    CHECK_EQUAL(cleanOutput("listReplace", R"(a := [1.5, 2.5]
b := [3.5]
print(a)
a = b
a.append(4.5)
print(a, a.len())
a = [1, 2]
print(a)
a = a.copy()
a = a
print(a)
a = [a[1], a[0], 7]
print(a)
a = []
print(a)
a.append(6)
c := [8.5]
a = c.copy()
a[0] = 1.0
print(a, c)
a = [0.5]
)"),
                "[1.5, 2.5]\n[3.5, 4.5] 2\n[1.0, 2.0]\n[1.0, 2.0]\n[2.0, 1.0, 7.0]\n[]\n[1.0] [8.5]\n");
}

TEST(aMovedListVariableIsFilledAgain) {
    CHECK_EQUAL(cleanOutput("listRefill", R"(a := [1, 2]
b := a
a = [5, 6]
print(a, b)
f(n: i64) :=
    xs := [n]
    ys := xs
    if n > 1 then
        xs = [10]
    else
        xs = ys.copy()
        ys.append(0)
    print(xs, ys)
f(1)
f(2)
)"),
                "[5, 6] [1, 2]\n[1] [1, 0]\n[10] [2]\n");
}

// Every value is taken before any variable is written, so a swap swaps.
TEST(severalListVariablesChangeAtOnce) {
    CHECK_EQUAL(cleanOutput("listSwap", R"(a := [1, 2]
b := [3]
a, b = b, a
print(a, b)
for i in 0 ..< 3 do
    a, b = b, a
print(a, b)
c := [9]
a, b, c = b, c, a
print(a, b, c)
n := 0
a, n = [4, 5], a.len()
print(a, n)
)"),
                "[3] [1, 2]\n[1, 2] [3]\n[3] [9] [1, 2]\n[4, 5] 1\n");
}

// The old list is freed once on every path, whether the new one comes in a branch, a round or before a `break`.
TEST(aReplacedListIsFreedOnceOnEveryPath) {
    CHECK_EQUAL(cleanOutput("listReplacePaths", R"(f(n: i64) :=
    xs := [n, 0]
    if n > 2 then
        xs = [1]
    elif n == 1 then
        print(xs[0])
        xs = [2]
        return
    print(xs.len())
    xs = [3]
for n in 0 .. 3 do
    f(n)
temps := [20.0, 80.0]
for step in 1 .. 3 do
    next := []
    for t in temps do
        next.append(t / 2)
    temps = next
print(temps)
g(stop: i64) :=
    row: List[i64] = []
    for i in 0 ..< 4 do
        if i == 2 then
            continue
        row = [i, i]
        if i == stop then
            break
        print(row[0])
    print(row)
g(0)
g(3)
g(9)
h(n: i64) :=
    xs := [0]
    while xs.len() < n do
        longer := xs.copy()
        longer.append(1)
        xs = longer
    print(xs)
h(1)
h(3)
newest := [0]
for i in 0 ..< 2 do
    for j in 0 ..< 2 do
        newest = [i, j]
        print(newest[0] + newest[1])
    print(newest.len())
)"),
                "2\n1\n2\n1\n[2.5, 10.0]\n[0, 0]\n0\n1\n[3, 3]\n0\n1\n3\n[3, 3]\n[0]\n[0, 1, 1]\n0\n1\n2\n1\n2\n2\n");
}

// What it is given settles a waiting list; written whole numbers leave it waiting, as `append` does.
TEST(aWaitingListTakesTheTypeItIsGiven) {
    CHECK_EQUAL(cleanOutput("listReplaceWaiting", R"(a := []
a = [1, 2]
a.append(0.5)
print(a)
b := []
c: List[u8] = [7]
b = c
print(b)
d := [1]
d = [2, 3]
print(d)
e := [1]
e = []
e.append(2.5)
print(e)
f: List[f64] = [1]
g := [4]
f = g
print(f)
h := []
h = [1.5]
print(h)
)"),
                "[1.0, 2.0, 0.5]\n[7]\n[2, 3]\n[2.5]\n[4.0]\n[1.5]\n");
}

// A large struct read from a list is its place there (docs/architecture/large-structs.md), so a line that frees or
// hands over that list before the struct is stored takes a copy first.
TEST(aLargeElementOutlivesItsReplacedList) {
    CHECK_EQUAL(cleanOutput("listReplaceLarge", R"(Big := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
xs := [Big(1, 2, 3, 4, 5)]
big := xs[0]
xs, big = [Big(6, 7, 8, 9, 10)], xs[0]
print(big.e, xs[0].e)
ys := [Big(11, 12, 13, 14, 15)]
xs, big = ys, ys[0]
print(big.e)
zs := [Big(16, 17, 18, 19, 20)]
moved, first := zs, zs[0]
print(first.e)
)"),
                "5.0 10.0\n15.0\n20.0\n");
}
