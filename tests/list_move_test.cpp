#include "test.h"

#include "build_helpers.h"

#include <string>

// `b := a` hands a list over and `a.copy()` makes another (docs/design/memory.md). Every program runs on a checked
// heap, which finds a list never freed, freed twice, or written after it was freed. Messages:
// tests/messages/check/fail_moved_lists.car.

namespace {

std::string cleanOutput(const std::string& testName, const std::string& source) {
    const ProgramRun run = buildAndRun(testName, source);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    return run.output;
}

} // namespace

TEST(aMovedListIsItsNewVariables) {
    CHECK_EQUAL(cleanOutput("listMove", R"(a := [1.5, 2.5]
b := a
b.append(3.5)
b[0] = 9.0
print(b, b.len())
c := b
d := c
print(d)
never := d
typed: List[f64] = [1, 2]
same: List[f64] = typed
print(same)
empty: List[f64] = []
filled := empty
filled.append(4)
print(filled)
u, n, v := filled, filled.len(), same
print(u, n, v)
)"),
                "[9.0, 2.5, 3.5] 3\n[9.0, 2.5, 3.5]\n[1.0, 2.0]\n[4.0]\n[4.0] 1 [1.0, 2.0]\n");
}

// Moving it reads it, so a waiting list is settled; a written type settles it as that.
TEST(aMoveSettlesAWaitingList) {
    CHECK_EQUAL(cleanOutput("listMoveWaiting", R"(a := [1, 2]
b := a
print(b, b[0] // 2)
c := [3, 4]
d: List[f64] = c
print(d)
e := []
e.append(5)
f := e
f.append(6)
print(f)
g := []
h: List[u8] = g
h.append(200)
print(h)
)"),
                "[1, 2] 0\n[3.0, 4.0]\n[5, 6]\n[200]\n");
}

// Moved on one path only, the list is freed on the other; on every path it is freed once.
TEST(aListMovedInABranchIsFreedOnce) {
    CHECK_EQUAL(cleanOutput("listMoveBranch", R"(f(n: i64) :=
    a := [n, 2]
    if n > 1 then
        b := a
        print(b)
        if n > 2 then
            return
    elif n == 1 then
        print(a[0])
    print(7)
g(n: i64) :=
    a := [n]
    if n > 1 then
        kept := a
    else
        kept := a.copy()
        a.append(5)
        print(a)
    kept.append(6)
    print(kept)
for n in 0 .. 3 do
    f(n)
for n in 1 .. 2 do
    g(n)
)"),
                "7\n1\n7\n[2, 2]\n7\n[3, 2]\n[1, 5]\n[1, 6]\n[2, 6]\n");
}

// One made in the round is moved in every round; one from outside may be moved where the loop then ends.
TEST(aListMovedInALoopIsFreedOnce) {
    CHECK_EQUAL(cleanOutput("listMoveLoop", R"(for i in 1 .. 3 do
    row := [i, i * 2]
    kept := row
    kept.append(0)
    print(kept)
f(stop: i64) :=
    a := [1, 2]
    for i in 0 ..< 3 do
        if i == stop then
            b := a
            print(b)
            break
        print(a[0])
    print(7)
f(0)
f(1)
f(9)
g() -> i64 :=
    a := [4, 5]
    for i in 0 ..< 3 do
        b := a
        return b[1]
    return 0
print(g())
)"),
                "[1, 2, 0]\n[2, 4, 0]\n[3, 6, 0]\n[1, 2]\n7\n1\n[1, 2]\n7\n1\n1\n1\n7\n5\n");
}

TEST(aCopyIsAListOfItsOwn) {
    CHECK_EQUAL(
        cleanOutput("listCopy", R"(Ball := struct
    x: f64
    mass: f64
a := [1.5, 2.5]
b := a.copy()
b[0] = 9.0
b.append(3.5)
a.append(0.5)
print(a, b)
empty: List[f64] = []
more := empty.copy()
more.append(1)
print(empty, more)
print([1, 2].copy(), a.copy().len(), a.copy()[1])
for x in a.copy() do
    a.append(x)
print(a)
flags := [true, false].copy()
print(flags)
balls := [Ball(1, 2), Ball(3, 4)]
others := balls.copy()
others[1].x = 8
print(balls[1].x, others[1].x, others[0].mass)
waiting := [1, 2]
print(waiting.copy())
long := []
for i in 0 ..< 1000 do
    long.append(i)
longer := long.copy()
long[999] = 0
longer.append(1000)
print(longer.len(), longer[999], longer[1000], long[999])
)"),
        "[1.5, 2.5, 0.5] [9.0, 2.5, 3.5]\n[] [1.0]\n[1, 2] 3 2.5\n[1.5, 2.5, 0.5, 1.5, 2.5, 0.5]\n" "[true, " "false]" "\n3.0 " "8.0 " "2" "." "0" "\n[1, 2]\n1001 " "999 1000 0\n");
}

// Each block leaks at the line that made it: a move makes none, a copy its own (docs/design/heap.md), and a copy of
// an empty list its first when it grows.
TEST(aCopyIsReportedWhereItWasMade) {
    const ProgramRun run = buildAndRun("listCopyLeak", R"(a := [1.5]
b := a
c := b.copy()
print(b, c)
d: List[u8] = []
e := d.copy()
e.append(1)
print(e)
)",
                                       {}, withoutFreeing());
    CHECK_EQUAL(run.output, "[1.5] [1.5]\n[1]\n");
    const std::string made = "caracal: never freed: 1 block, 64 bytes, a List[f64] made at program.car:1:6\n";
    const std::string copied = "caracal: never freed: 1 block, 64 bytes, a List[f64] made at program.car:3:6\n";
    const std::string grown = "caracal: never freed: 1 block, 64 bytes, a List[u8] made at program.car:6:6\n";
    CHECK(run.errors.starts_with(made + copied + grown));
    CHECK_EQUAL(run.exitCode, leakExitCode);
}
