#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

#include <string>

// Looks that change (docs/design/memory.md): `p := mut ps[3]` names an element where it lies, `v := mut ball.velocity`
// a field, and `for p in mut ps` each element in turn. Every program runs with its structs by address and by value, as
// a look reaches both. Messages: tests/messages/check/fail_looks.car, fail_looks_used_later.car and
// fail_lost_changes.car.

namespace {

const std::string balls = R"(Vec2 := struct
    x: f64
    y: f64
    flip(mut self) := self.x = -self.x

Ball := struct
    position: Vec2
    velocity: Vec2
    mass: f64 = 1.0
    fall(mut self, dt: f64) -> f64 :=
        self.velocity.y -= 10 * dt
        self.position.y += self.velocity.y * dt
        return self.position.y

ballAt(x: f64) := Ball(Vec2(x, 0), Vec2(1, 0))
double(mut value: f64) := value *= 2
trade(mut a: f64, mut b: f64) :=
    kept := a
    a = b
    b = kept

)";

const std::string bounds = R"(Bounds := struct
    low: f64
    high: f64
    check low <= high

Pair := struct
    inner: Bounds
    most: f64
    check inner.high <= most

)";

// The script stops at a check, after printing this much.
void checkStops(const std::string& name, const std::string& script, const std::string& printed,
                const std::string& failed) {
    const ProgramRun run = buildAndRun(name, bounds + script);
    CHECK_EQUAL(run.output, printed);
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.contains("check failed: " + failed));
}

} // namespace

TEST(aLookChangesItsElement) {
    const std::string source = balls + R"(bs := [ballAt(0), ballAt(5), ballAt(9)]
b := mut bs[1]
b.mass = 4
b.velocity.x += 0.5
print(b.mass, bs[1].mass, bs[1].velocity.x)
print(b.fall(0.5), bs[1].position.y)
bs[1].mass = 7
print(b.mass)
kept := b
b = ballAt(3)
print(bs[1].position.x, kept.position.x, bs[0].position.x, bs[2].position.x)
double(b.position.x)
b.velocity.flip()
print(bs[last - 1].position.x, bs[1].velocity.x)
xs := [1, 2, 3]
x := mut xs[last]
x = 10
x += xs[0]
print(xs, x * 2)
flags := [true, true]
flag := mut flags[0]
flag = not flag
print(flags)
small: List[u8] = [1, 2]
s := mut small[1]
s += 200
print(small)
)";
    CHECK_EQUAL(outputAtEveryLimit("lookElement", source), R"(4.0 4.0 1.5
-2.5 -2.5
7.0
3.0 5.0 0.0 9.0
6.0 -1.0
[1, 2, 11] 22
[false, true]
[1, 202]
)");
}

TEST(aLookChangesItsField) {
    const std::string source = balls + R"(b := ballAt(2)
v := mut b.velocity
v.y = 3
v.x += v.y
print(b.velocity, v)
v = Vec2(8, 9)
v.flip()
print(b.velocity.x, b.position.x)
m := mut b.mass
m *= 5
double(m)
print(b.mass)
px := mut b.position.x
trade(px, m)
print(b.position.x, b.mass)
bs := [ballAt(0), ballAt(5)]
p := mut bs[1].position
p.y = 6
print(p)
y := mut bs[1].position.y
y += 1
print(bs[1].position)
pair := (low := 1, high := 2)
low := mut pair.low
low = -4
print(pair)
)";
    CHECK_EQUAL(outputAtEveryLimit("lookField", source), R"(Vec2(x = 4.0, y = 3.0) Vec2(x = 4.0, y = 3.0)
-8.0 2.0
10.0
10.0 2.0
Vec2(x = 5.0, y = 6.0)
Vec2(x = 5.0, y = 7.0)
(low := -4, high := 2)
)");
}

TEST(aLookWorksInAFunctionAndAMethod) {
    const std::string source = balls + R"(Pool := struct
    ball: Ball
    push(mut self) :=
        v := mut self.ball.velocity
        v.x += 1

stop(mut b: Ball) :=
    v := mut b.velocity
    v.x = 0
    side := mut b.position.x
    side = 100

most(n: i64) -> i64 :=
    xs := [0, 0, 0]
    for i in 0 ..< 3 do
        x := mut xs[i]
        x += n * i
    return xs[0] + xs[1] + xs[2]

b := ballAt(2)
stop(b)
pool := Pool(b)
pool.push()
pool.push()
print(b.velocity.x, b.position.x, pool.ball.velocity.x, most(5))
)";
    CHECK_EQUAL(outputAtEveryLimit("lookFunction", source), "0.0 100.0 2.0 15\n");
}

TEST(aLookLoopChangesEachElement) {
    const std::string source = balls + R"(bs := [ballAt(0), ballAt(5), ballAt(9)]
for b in mut bs do
    v := mut b.velocity
    v.y = b.position.x
    b.position.x += 1
    if b.position.x > 5 then
        continue
    b.mass = 0
for b in bs do
    print(b.position.x, b.velocity.y, b.mass)
xs := [1, 2, 3, 4]
for x in mut xs do
    if x == 4 then
        break
    x = x * 10
    for y in [5, 6] do
        x += y
print(xs)
)";
    CHECK_EQUAL(outputAtEveryLimit("lookLoop", source), R"(1.0 0.0 0.0
6.0 5.0 1.0
10.0 9.0 1.0
[21, 31, 41, 4]
)");
}

// An `=` of several changes looks too: every value is read before the first is written.
TEST(aLookChangesAmongSeveral) {
    const std::string source = balls + R"(xs := [1.0, 2.0]
b := ballAt(7)
x := mut xs[0]
px := mut b.position.x
x, px = px, x
print(xs[0], b.position.x)
pair := (a := (1, 2), b := 3)
first := mut pair.a[0]
other := 4
first, other = other, first
print(pair, other)
)";
    CHECK_EQUAL(outputAtEveryLimit("lookSeveral", source), "7.0 1.0\n(a := (4, 2), b := 3) 1\n");
    checkStops("lookCheckSeveral", R"(b := Bounds(0, 1)
least := mut b.low
other := 5.0
least, other = other, least
print(other)
)",
               "", "low <= high");
}

// Two looks into one list may be used side by side, at two elements or at one (the user's rule): a change through
// either name is seen through the other.
TEST(twoLooksMayNameOneElement) {
    const std::string source = balls + R"(bs := [ballAt(0), ballAt(5)]
a := mut bs[0]
b := mut bs[1]
b.mass += a.mass
a.mass = 0
print(a.mass, b.mass)
i := 1
c := mut bs[i]
c.mass += b.mass
b.position.y = 8
print(b.mass, c.mass, c.position.y, bs[1].mass)
b.velocity.flip()
kept := c
c = ballAt(9)
print(b.position.x, b.mass, kept.mass, kept.velocity.x)
xs := [1, 2]
x := mut xs[last]
y := mut xs[last]
y += 3
x *= 2
print(x, y, xs)
)";
    CHECK_EQUAL(outputAtEveryLimit("twoLooks", source), R"(0.0 2.0
4.0 4.0 8.0 4.0
9.0 1.0 4.0 -1.0
10 10 [1, 10]
)");
}

TEST(twoLooksMayNameOneField) {
    const std::string source = balls + R"(ball := ballAt(3)
p := mut ball.position
q := mut ball.position
x := mut q.x
p.x += 1
x *= 2
q.y = 5
print(p.x, p.y, x, ball.position.x)
)";
    CHECK_EQUAL(outputAtEveryLimit("twoLooksField", source), R"(8.0 5.0 8.0 8.0
)");
}

// Each ball meets every ball, itself too; a pair loop meets each pair once.
TEST(aLookLoopRunsInsideAnother) {
    const std::string source = balls + R"(bs := [ballAt(0), ballAt(1), ballAt(2)]
for a in mut bs do
    for b in mut bs do
        b.mass += 1
        a.velocity.x += b.mass
    print(a.mass, a.velocity.x)
for i in 0 ..< bs.len() do
    for j in i + 1 ..< bs.len() do
        a := mut bs[i]
        b := mut bs[j]
        a.velocity.y += b.position.x
        b.velocity.y -= a.position.x
print(bs[0].velocity.y, bs[1].velocity.y, bs[2].velocity.y)
)";
    CHECK_EQUAL(outputAtEveryLimit("twoLooksLoops", source), R"(2.0 7.0
3.0 10.0
4.0 13.0
3.0 2.0 -1.0
)");
}

// What a line read through one look stays as it was when the other changes the same element later in the line.
TEST(aReadKeepsItsValueWhenAnotherLookChangesIt) {
    const std::string source = balls + R"(bump(mut m: f64) -> f64 :=
    m += 1
    return m

weigh(b: Ball, more: f64) -> f64 := b.mass * 100 + more

bs := [ballAt(1), ballAt(2)]
a := mut bs[0]
b := mut bs[0]
print(weigh(a, bump(b.mass)), weigh(b, bump(a.mass)))
pair := (a, bump(b.mass))
print(pair[0].mass, pair[1], a.mass)
)";
    CHECK_EQUAL(outputAtEveryLimit("twoLooksRead", source), R"(102.0 203.0
3.0 4.0 4.0
)");
}

// Looks at rows, one of them growing the row the other names; and at a list in a struct's field.
TEST(twoLooksMayNameOneRow) {
    const std::string source = R"(Ship := struct
    name: i64
    points: List[f64] = []

grid := [[1, 2], [3]]
row := mut grid[0]
same := mut grid[0]
other := grid[1]
for i in 0 ..< 20 do
    same.append(i)
print(row.len(), row[last], grid[0].len(), other)
row = [7]
print(same, grid)
for r in mut grid do
    for s in mut grid do
        s.append(r.len())
print(grid)
ships := [Ship(1, [0.5]), Ship(2)]
a := mut ships[0]
b := mut ships[0]
b.points.append(1.5)
a.points.append(2.5)
print(b.points, a.points)
a = Ship(3, [4.0])
print(b.name, b.points)
first := mut b.points
second := mut a.points
first.append(5.0)
second.append(6.0)
print(first, second)
)";
    CHECK_EQUAL(outputAtEveryLimit("twoLooksRows", source), R"(22 19 22 [3]
[7] [[7], [3]]
[[7, 1, 2], [3, 2, 2]]
[0.5, 1.5, 2.5] [0.5, 1.5, 2.5]
3 [4.0]
[4.0, 5.0, 6.0] [4.0, 5.0, 6.0]
)");
}

// A list waiting for its type is settled by a look at it, as by any read.
TEST(aLookSettlesAWaitingList) {
    const std::string source = R"(waits := [0, 0]
w := mut waits[0]
w = 5
for q in mut waits do
    q += 1
print(waits)
)";
    CHECK_EQUAL(outputAtEveryLimit("lookWaiting", source), "[6, 1]\n");
}

// What was read from a look before its element changed keeps what it was, also where the list grows and moves.
TEST(aLookReadBeforeAChangeKeepsWhatItWas) {
    const std::string source = balls + R"(bump(mut m: f64) -> f64 :=
    m += 1
    return m

weigh(b: Ball, more: f64) -> f64 := b.mass * 100 + more

bs := [ballAt(1)]
b := mut bs[0]
bs.append(b)
c := mut bs[0]
c.mass = 5
print(bs[0].mass, bs[1].mass, bs.len())
before := c
c.mass = 6
print(before.mass, c.mass)
print(c.mass + bump(c.mass), c.mass)
ones := [ballAt(1)]
for d in mut ones do
    print(weigh(d, bump(ones[0].mass)), weigh(ones[0], bump(d.mass)))
)";
    CHECK_EQUAL(outputAtEveryLimit("lookReadBefore", source), "5.0 1.0 2\n5.0 6.0\n13.0 7.0\n102.0 203.0\n");
}

// Once a look is done with, its list may grow: after its last use, in a branch that leaves, in a round of its own.
TEST(aListGrowsOnceItsLookIsDone) {
    const std::string source = balls + R"(xs := [1, 2]
x := mut xs[0]
x = 5
xs.append(3)
for i in 0 ..< 3 do
    y := mut xs[i]
    y += 1
    xs.append(y)
z := mut xs[0]
while true do
    z += 1
    if z > 8 then
        xs.append(100)
        break
print(xs)
)";
    CHECK_EQUAL(outputAtEveryLimit("lookGrows", source), "[9, 3, 4, 6, 3, 4, 100]\n");
}

// Checked after each line, every struct holding the part too (docs/design/checks.md).
TEST(aLooksChangeIsChecked) {
    const std::string list = "bs := [Bounds(0, 1), Bounds(2, 3)]\n";
    checkStops("lookCheckElement", list + R"(b := mut bs[1]
b = Bounds(5, 10)
print(bs[1].low)
b.low = 20
print(b)
)",
               "5.0\n", "low <= high");
    checkStops("lookCheckField", list + R"(least := mut bs[1].low
least = 3
print(least)
least = 4
print(least)
)",
               "3.0\n", "low <= high");
    checkStops("lookCheckLoop", list + R"(for b in mut bs do
    b.high = 2.5
    print(b.low)
    b.low = 2.6
)",
               "0.0\n", "low <= high");
    checkStops("lookCheckHolder", R"(p := Pair(Bounds(0, 1), 5)
i := mut p.inner
i.high = 4
print(p.inner.high)
i.high = 6
)",
               "4.0\n", "inner.high <= most");
}

TEST(aLookOutsideItsListStopsTheProgram) {
    const ProgramRun run = buildAndRun("lookOutside", "xs := [1, 2]\ni := 2\nx := mut xs[i]\nx = 5\n");
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.contains(":3:12"));
}

// Its list's memory lives until the look is done with.
TEST(aListLivesAsLongAsItsLook) {
    const ProgramRun run = buildAndRun("lookKeepsList", R"(make(n: i64) -> i64 :=
    xs := [n, 2]
    x := mut xs[0]
    ys := [7, 7]
    x += ys[0]
    zs := [9, 9]
    return x + zs[0]

# Written whole, the look is the list's last use.
ending(n: i64) -> i64 :=
    xs := [n, 2]
    x := mut xs[0]
    ys := [7, 7]
    x = 40
    return ys[0]

print(make(1), ending(1))
)");
    CHECK_EQUAL(run.output, "17 7\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}
