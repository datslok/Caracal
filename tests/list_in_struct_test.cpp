#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "lower/lower.h"

#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <memory>
#include <set>
#include <string>
#include <tuple>

// Structs holding lists (docs/design/memory.md): moved, copied only by `.copy()`, freed after their last use, and a
// list taken out of a field. Every program runs on a checked heap, which finds a list never freed, freed twice, or
// written after it was freed, and with every struct passed by address, only the large ones, or none. Messages:
// tests/messages/check/fail_lists_in_structs.car and fail_taken_fields.car.

namespace {

// 32 bytes, passed as numbers; with two lists it is large.
const std::string mesh = R"(Mesh := struct
    id: i64
    points: List[f64] = []

Two := struct
    low: List[f64]
    high: List[i64]
    name: i64 = 7

)";

// How often the program's code, before LLVM's optimiser, gives back a place in the frame, and uses one after that.
struct Places {
    int ended = 0;
    int usedAfterEnd = 0;
};

// In the order the code is written, so only for source without loops.
Places placesIn(const std::string& source) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(source);
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::LoweredProgram program =
        lower::lowerProgram(front->program, front->files, front->names, lower::Options{}, context);
    Places places;
    for (const llvm::Function& function : *program.module) {
        std::set<const llvm::Value*> ended;
        for (const llvm::Instruction& instruction : llvm::instructions(function)) {
            const auto* intrinsic = llvm::dyn_cast<llvm::IntrinsicInst>(&instruction);
            const bool ends = intrinsic && intrinsic->getIntrinsicID() == llvm::Intrinsic::lifetime_end;
            for (const llvm::Value* operand : instruction.operand_values()) {
                const llvm::Value* place =
                    operand->getType()->isPointerTy() ? operand->stripInBoundsOffsets() : operand;
                if (!llvm::isa<llvm::AllocaInst>(place)) {
                    continue;
                }
                places.usedAfterEnd += ended.contains(place) ? 1 : 0;
                if (ends) {
                    places.ended += 1;
                    ended.insert(place);
                }
            }
        }
    }
    return places;
}

} // namespace

TEST(aStructHoldsAList) {
    CHECK_EQUAL(outputAtEveryLimit("structList", mesh + R"(ship := Mesh(1, [0.5, 2])
ship.points.append(3.5)
ship.points[0] = 9
ship.points[1] += 1
ship.id = 4
print(ship)
print(ship.points, ship.points.len(), ship.points[last], ship.id)
ship.points.reserve(100)
ship.points.shrinkToFit()
total := 0.0
for point in ship.points do
    total += point
print(total)
for point in mut ship.points do
    point *= 2
print(ship.points)
ship.points = [1, 2]
print(ship)
ship.points.clear()
print(ship)
two := Two(high = [1, 2], low = [0.5])
two.high.append(3)
two.low.append(two.high[0] -> f64)
print(two)
print(Mesh(5, [1.5]), Mesh(6, [1, 2]).points.len())
never := Mesh(7, [1.5])
)"),
                R"(Mesh(id = 4, points = [9.0, 3.0, 3.5])
[9.0, 3.0, 3.5] 3 3.5 4
15.5
[18.0, 6.0, 7.0]
Mesh(id = 4, points = [1.0, 2.0])
Mesh(id = 4, points = [])
Two(low = [0.5, 1.0], high = [1, 2, 3], name = 7)
Mesh(id = 5, points = [1.5]) 2
)");
}

// A default is worked out at each build, so no two structs share a list, as Python's would.
TEST(aDefaultListIsEachStructsOwn) {
    CHECK_EQUAL(outputAtEveryLimit("structListDefault", mesh + R"(Pile := struct
    sizes: List[i64] = [1, 2]
    again: List[i64] = sizes.copy()
    count: i64 = sizes.len()

a := Mesh(1)
b := Mesh(2)
a.points.append(1.5)
print(a, b)
p := Pile()
q := Pile([5])
p.sizes.append(3)
print(p, q)
)"),
                R"(Mesh(id = 1, points = [1.5]) Mesh(id = 2, points = [])
Pile(sizes = [1, 2, 3], again = [1, 2], count = 2) Pile(sizes = [5], again = [5], count = 1)
)");
}

// A list variable given to a field is moved in, a waiting one taking the field's type.
TEST(aListIsMovedIntoAStruct) {
    CHECK_EQUAL(outputAtEveryLimit("structListMovedIn", mesh + R"(points := [1.5, 2.5]
ship := Mesh(1, points)
ship.points.append(3.5)
print(ship)
waits := []
waits.append(2)
other := Mesh(points = waits, id = 3)
print(other)
more := [4.5]
other.points = more
more = [7.5]
print(other, more)
)"),
                R"(Mesh(id = 1, points = [1.5, 2.5, 3.5])
Mesh(id = 3, points = [2.0])
Mesh(id = 3, points = [4.5]) [7.5]
)");
}

TEST(aStructWithAListIsMovedWhole) {
    CHECK_EQUAL(outputAtEveryLimit("structListMove", mesh + R"(a := Mesh(1, [1.5])
b := a
b.points.append(2.5)
print(b)
c := Mesh(2, [9])
c = b
print(c)
b = Mesh(3)
b.points.append(4)
b, c = c, b
print(b, c)
f(n: i64) :=
    ship := Mesh(n, [n -> f64])
    if n > 1 then
        kept := ship
        print(kept)
        if n > 2 then
            return
    print(n)
for n in 1 .. 3 do
    f(n)
before := Two([1.5], [1])
for n in 1 .. 3 do
    after := Two([n -> f64], before.high.copy())
    after.high.append(n)
    before = after
print(before)
)"),
                R"(Mesh(id = 1, points = [1.5, 2.5])
Mesh(id = 1, points = [1.5, 2.5])
Mesh(id = 1, points = [1.5, 2.5]) Mesh(id = 3, points = [4.0])
1
Mesh(id = 2, points = [2.0])
2
Mesh(id = 3, points = [3.0])
Two(low = [3.0], high = [1, 1, 2, 3], name = 7)
)");
}

TEST(aCopiedStructHasListsOfItsOwn) {
    CHECK_EQUAL(outputAtEveryLimit("structListCopy", mesh + R"(Grid := struct
    rows: List[List[i64]]
    mesh: Mesh

a := Mesh(1, [1.5])
b := a.copy()
b.points.append(2.5)
b.id = 2
print(a, b)
grid := Grid([[1], [2, 3]], a)
same := grid.copy()
same.rows[1].append(4)
same.mesh.points[0] = 8
print(grid)
print(same)
alone := grid.mesh.copy()
alone.points.clear()
print(alone, grid.mesh, Mesh(5, [5]).copy())
)"),
                R"(Mesh(id = 1, points = [1.5]) Mesh(id = 2, points = [1.5, 2.5])
Grid(rows = [[1], [2, 3]], mesh = Mesh(id = 1, points = [1.5]))
Grid(rows = [[1], [2, 3, 4]], mesh = Mesh(id = 1, points = [8.0]))
Mesh(id = 1, points = []) Mesh(id = 1, points = [1.5]) Mesh(id = 5, points = [5.0])
)");
}

// The other fields still work, and the struct is whole again once the field has a new list.
TEST(aListIsTakenOutOfAField) {
    CHECK_EQUAL(outputAtEveryLimit("structListTaken", mesh + R"(Holder := struct
    mesh: Mesh
    tag: i64

ship := Mesh(1, [1.5])
shapes := [[0.5]]
shapes.append(ship.points)
print(shapes, ship.id)
ship.points = [2.5]
print(ship)
two := Two([1], [2])
both := Two(two.low, two.high)
print(both, two.name)
holder := Holder(Mesh(3, [3]), 4)
inner := Mesh(0)
inner = holder.mesh
print(inner, holder.tag)
holder.mesh = Mesh(5)
print(holder)
g(n: i64) :=
    ship := Mesh(n, [n -> f64])
    kept := [[0.5]]
    if n > 1 then
        kept.append(ship.points)
    else
        ship.points.append(7)
        print(ship)
    print(kept, ship.id)
g(1)
g(2)
for n in 1 .. 2 do
    both.low = [n -> f64]
    shapes.append(both.low)
print(shapes)
)"),
                R"([[0.5], [1.5]] 1
Mesh(id = 1, points = [2.5])
Two(low = [1.0], high = [2], name = 7) 7
Mesh(id = 3, points = [3.0]) 4
Holder(mesh = Mesh(id = 5, points = []), tag = 4)
Mesh(id = 1, points = [1.0, 7.0])
[[0.5]] 1
[[0.5], [2.0]] 2
[[0.5], [1.5], [1.0], [2.0]]
)");
}

// Naming a field is a look at it, as naming an element is; `mut` lets it change. The last two structs are named no
// more once looked at, yet their lists stay.
TEST(aFieldsListIsLookedAt) {
    CHECK_EQUAL(outputAtEveryLimit("structListLook", mesh + R"(Holder := struct
    mesh: Mesh
    tag: i64

ship := Mesh(1, [1.5, 2.5])
points := mut ship.points
ship.points[0] = 4
print(points, points[last])
for point in points do
    print(point)
changing := mut ship.points
changing.append(5)
changing[1] = 0
print(ship)
changing = [6]
print(ship)
holder := Holder(ship, 2)
inside := holder.mesh
print(inside.points, inside.id)
mesh := mut holder.mesh
mesh.points.append(7)
mesh.id = 9
print(holder)
read := Mesh(3, [8])
eight := read.points
print(eight)
grown := Mesh(4, [8.5])
growing := mut grown.points
growing.append(9)
print(growing)
)"),
                R"([4.0, 2.5] 2.5
4.0
2.5
Mesh(id = 1, points = [4.0, 0.0, 5.0])
Mesh(id = 1, points = [6.0])
[6.0] 1
Holder(mesh = Mesh(id = 9, points = [6.0, 7.0]), tag = 2)
[8.0]
[8.5, 9.0]
)");
}

// A list inside is cut to its ends as a grid's row is; the struct stays on one line.
TEST(aLongListInAStructPrintsItsEnds) {
    std::string whole = "Mesh(id = 1, points = [0.0";
    for (int point = 1; point < 60; ++point) {
        whole += ", " + std::to_string(point) + ".0";
    }
    CHECK_EQUAL(outputAtEveryLimit("structListLong", mesh + R"(ship := Mesh(1)
for n in 0 ..< 60 do
    ship.points.append(n)
print(ship)
print(ship, all = true)
print(ship, 5, decimals = 2)
)"),
                "Mesh(id = 1, points = [0.0, 1.0, 2.0, ..., 57.0, 58.0, 59.0] (60 elements))\n" + whole + "])\n" +
                    "Mesh(id = 1, points = [0.00, 1.00, 2.00, ..., 57.00, 58.00, 59.00] (60 elements)) 5\n");
}

// A tuple holding a list is moved and copied as a struct is; unpacked, its lists go to the new names.
TEST(aTupleHoldsAList) {
    CHECK_EQUAL(outputAtEveryLimit("tupleList", R"(xs := [1, 2]
pair := (xs, 1.5)
pair[0].append(3)
print(pair, pair[0].len(), pair[0][last], pair[1])
named := (low := [0.5], high := 7)
named.low = [1, 2]
named.high += 1
print(named)
moved := pair
again := moved.copy()
again[0][0] = 9
print(moved, again)
low, n := named
low.append(n)
print(low, n)
a, (b, _), c := ([1], ([2.5], [3]), 4)
print(a, b, c)
a, b = [5], [6.5]
print(a, b)
wide: (List[f64], f64) = ([1, 2], 3)
u: (List[i64], i64) = ([4], 5)
wider: (List[i64], f64) = u
print(wide, wider)
rows, count := ([7, 8], 2)
rows, count = ([9], 3)
print(rows, count, ([1, 2], 1)[0].len())
)"),
                R"(([1, 2, 3], 1.5) 3 3 1.5
(low := [1.0, 2.0], high := 8)
([1, 2, 3], 1.5) ([9, 2, 3], 1.5)
[1.0, 2.0, 8.0] 8
[1] [2.5] 4
[5] [6.5]
([1.0, 2.0], 3.0) ([4], 5.0)
[9] 3 2
)");
}

// Freed with the list, and each changed, replaced and looked at where it lies.
TEST(aListHoldsStructsWithLists) {
    CHECK_EQUAL(outputAtEveryLimit("listOfStructLists", mesh + R"(ships := [Mesh(1, [1.5]), Mesh(2)]
third := Mesh(3, [3])
ships.append(third)
ships[1].points.append(2)
ships[1].points[0] += 0.5
ships[0].points = [7]
ships[2].id = 9
print(ships[1], ships[1].points[0], ships[0].points.len())
ships[0] = Mesh(4, [4])
for ship in ships do
    print(ship.id, ship.points)
for ship in mut ships do
    ship.points.append(0)
for point in mut ships[0].points do
    point += 1
first := ships[0]
print(first.points[0], first.id)
second := mut ships[1]
second.points.clear()
second.points = [8, 8]
points := mut ships[2].points
points.append(5)
print(ships)
copied := ships.copy()
copied[0].points[0] = 0
alone := ships[1].copy()
ships.clear()
print(ships.len(), copied[0], alone)
for n in 0 ..< 20 do
    ships.append(Mesh(n, [n -> f64]))
print(ships[19])
pairs := [([1, 2], 0.5)]
pairs[0][0].append(3)
pairs.append(([4], 1))
print(pairs)
)"),
                R"(Mesh(id = 2, points = [2.5]) 2.5 1
4 [4.0]
2 [2.5]
9 [3.0]
5.0 4
[
    Mesh(id = 4, points = [5.0, 1.0]),
    Mesh(id = 2, points = [8.0, 8.0]),
    Mesh(id = 9, points = [3.0, 0.0, 5.0])
]
0 Mesh(id = 4, points = [0.0, 1.0]) Mesh(id = 2, points = [8.0, 8.0])
Mesh(id = 19, points = [19.0])
[([1, 2, 3], 0.5), ([4], 1.0)]
)");
}

// A struct's `check` may read its lists, and runs after any change in them, also far inside.
TEST(aCheckReadsAStructsList) {
    const std::string curve = R"(Curve := struct
    xs: List[f64]
    ys: List[f64]
    check xs.len() == ys.len()

World := struct
    curves: List[Curve]
    check curves.len() < 3

world := World([Curve([1], [2]), Curve([], [])])
)";
    CHECK_EQUAL(outputAtEveryLimit("structListCheck", curve + R"(world.curves[0].xs[0] = 5
world.curves[1] = Curve([1, 2], [3, 4])
print(world)
)"),
                R"(World(curves = [Curve(xs = [5.0], ys = [2.0]), Curve(xs = [1.0, 2.0], ys = [3.0, 4.0])])
)");
    for (const auto& [name, change, line] :
         {std::tuple("structListCheckInside", "world.curves[0].xs.append(1)",
                     "error at run time: check failed: xs.len() == ys.len()"),
          std::tuple("structListCheckOuter", "world.curves.append(Curve([], []))",
                     "error at run time: check failed: curves.len() < 3"),
          std::tuple("structListCheckLook", "xs := mut world.curves[1].xs\nxs.append(1)",
                     "error at run time: check failed: xs.len() == ys.len()"),
          std::tuple("structListCheckField", "world.curves[0].xs = [1, 2]",
                     "error at run time: check failed: xs.len() == ys.len()")}) {
        const ProgramRun run = buildAndRun(name, curve + change + "\nprint(7)\n");
        CHECK_EQUAL(run.output, "");
        CHECK_EQUAL(run.errors.substr(0, run.errors.find('\n')), line);
        CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    }
}

// Values nothing names, read and looped over, and a look's field given to a `mut` parameter.
TEST(aStructsListIsReadWhereItIsMade) {
    CHECK_EQUAL(outputAtEveryLimit("structListFresh", mesh + R"(bump(mut id: i64) := id += 1
grow(mut x: f64) := x += 1
for x in Mesh(1, [3, 4]).points do
    print(x)
for x in [Mesh(1, [5])][0].points do
    print(x)
for m in [Mesh(1, [6]), Mesh(2)] do
    print(m)
xs := Mesh(1, [7]).points
xs.append(8)
print(xs, Mesh(9, [9]).copy().points[0])
m := Mesh(1, [1.5])
ms := [m.copy(), m]
bump(ms[1].id)
grow(ms[1].points[0])
print(ms)
)"),
                R"(3.0
4.0
5.0
Mesh(id = 1, points = [6.0])
Mesh(id = 2, points = [])
[7.0, 8.0] 9.0
[Mesh(id = 1, points = [1.5]), Mesh(id = 2, points = [2.5])]
)");
}

// The struct is last used where its list is read, but its lists are freed only after the element is. Read from the
// code, as running it shows nothing: LLVM keeps so small a program's structs out of the frame (the user's choice, Dec
// 13 2026).
TEST(aNamelessStructsPlaceLastsUntilItsListsAreFreed) {
    const Places places = placesIn(mesh + R"(print(Two([1.5, 2.5], [1]).low[1])
)");
    CHECK_EQUAL(places.ended, 1);
    CHECK_EQUAL(places.usedAfterEnd, 0);
}

// A list of a blank's type waits, but a blank may be a list, and a part lends its list.
TEST(listsInStructsWithBlanksAndParts) {
    CHECK_EQUAL(outputAtEveryLimit("structListBlank", mesh + R"(Pair[T] := struct
    first: T
    second: T
    tags: List[i64] = []

Ship := struct
    use mesh: Mesh
    speed: f64

xs := [1.5]
pair := Pair(xs, [2.5])
pair.first.append(3)
pair.tags.append(4)
print(pair, Pair(1, 2.5))
ship := Ship(Mesh(1, [1]), 2)
ship.points.append(2)
print(ship, ship.points[0])
other := Ship(id = 3, points = [5], speed = 1)
print(other)
)"),
                R"(Pair(first = [1.5, 3.0], second = [2.5], tags = [4]) Pair(first = 1.0, second = 2.5, tags = [])
Ship(mesh = Mesh(id = 1, points = [1.0, 2.0]), speed = 2.0) 1.0
Ship(mesh = Mesh(id = 3, points = [5.0]), speed = 1.0)
)");
}
