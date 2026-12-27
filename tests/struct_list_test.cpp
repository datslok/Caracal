#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

#include <string>

// Lists of structs and tuples holding no list (docs/design/lists.md): packed in the list's block, read and changed
// where they lie. A large one is read by its address (docs/architecture/large-structs.md), so each program runs with
// every struct by address, with the default, and with none. Messages: tests/messages/check/fail_struct_lists.car.

namespace {

const std::string particles = R"(Vec2 := struct
    x: f64
    y: f64

Particle := struct
    position: Vec2
    mass: f64
    alive: bool = true
    kind: u8 = 3
    move(mut self, step: Vec2) -> f64 :=
        self.position.x += step.x
        self.position.y += step.y
        return self.position.x
    take(mut self, other: Particle) :=
        self.mass = 0
        self.mass += other.mass
        self.position = other.position

at(x: f64, mass: f64) := Particle(Vec2(x, 0), mass)
weight(p: Particle) -> f64 := p.mass * 10
both(p: Particle, moved: f64) -> f64 := p.position.x * 100 + moved
double(mut value: f64) := value *= 2

)";

} // namespace

TEST(aListOfStructsIsReadByPosition) {
    const std::string source = particles + R"(ps := [at(1, 2), Particle(Vec2(3, 4), 5, false), at(6, 7)]
print(ps.len(), ps[0].position.x, ps[1].position.y, ps[last].mass)
print(ps[1])
print(ps[1].alive, ps[2].alive, ps[1].kind)
second := ps[1]
ps[1].mass = 50
print(second.mass, ps[1].mass, weight(ps[1]))
print(ps[0] == at(1, 2), ps[0] == ps[1])
chosen := if second.alive then ps[0] else ps[2]
print(chosen.mass)
)";
    CHECK_EQUAL(outputAtEveryLimit("structListRead", source), R"(3 1.0 4.0 7.0
Particle(position = Vec2(x = 3.0, y = 4.0), mass = 5.0, alive = false, kind = 3)
false true 3
5.0 50.0 500.0
true false
7.0
)");
}

TEST(anElementsFieldChangesInTheList) {
    const std::string source = particles + R"(ps := [at(1, 2), at(3, 4)]
ps[0].mass = 9
ps[1].position.x += 0.5
ps[1].position.y += 0.25
ps[1].alive = not ps[1].alive
ps[0].position = Vec2(7, 8)
double(ps[0].mass)
print(ps[1].move(Vec2(1, 1)))
for i in 0 ..< ps.len() do
    ps[i].kind += 1
    ps[i].move(Vec2(0, 2))
for p in ps do
    print(p)
ps[0] = at(5, 6)
print(ps[0].position.x, ps[0].mass)
xs := [1.5, 2.5]
double(xs[1])
print(xs)
)";
    CHECK_EQUAL(outputAtEveryLimit("structListChanged", source), R"(4.5
Particle(position = Vec2(x = 7.0, y = 10.0), mass = 18.0, alive = true, kind = 4)
Particle(position = Vec2(x = 4.5, y = 3.25), mass = 4.0, alive = false, kind = 4)
5.0 6.0
[1.5, 5.0]
)");
}

// A full list moves to a bigger block, so an element appended to its own list is copied before the old one is freed.
TEST(aListOfStructsGrows) {
    const std::string source = particles + R"(ps := []
for i in 0 ..< 100 do
    ps.append(at(i, 1))
print(ps.len(), ps[0].position.x, ps[99].position.x)
again := [at(8, 2)]
for i in 0 ..< 10 do
    again.append(again[0])
    again[0].mass += 1
print(again.len(), again[0].mass, again[1].mass, again[last].mass, again[last].position.x)
mass := 0.0
position := 0.0
for p in again do
    mass += p.mass
    position += p.position.x
print(mass, position)
again.clear()
again.shrinkToFit()
again.reserve(3)
again.append(ps[7])
print(again[0].position.x)
)";
    CHECK_EQUAL(outputAtEveryLimit("structListGrows", source), "100 0.0 99.0\n11 12.0 2.0 11.0 8.0\n77.0 88.0\n7.0\n");
}

// An element read before its list changes in the same line keeps what it was, as a variable does.
TEST(anElementReadBeforeAChangeKeepsWhatItWas) {
    const std::string source = particles + R"(ps := [at(1, 2), at(3, 4)]
print(both(ps[0], ps[0].move(Vec2(1, 0))))
ps[0].take(ps[1])
print(ps[0].mass, ps[0].position.x)
ps[1].take(ps[1])
print(ps[1].mass)
ps[0] = ps[1]
ps[1] = ps[1]
print(ps[0] == ps[1])
)";
    CHECK_EQUAL(outputAtEveryLimit("structListReadFirst", source), "102.0\n4.0 3.0\n4.0\ntrue\n");
}

// The list is freed only once its element has been used, wherever that is.
TEST(aListLivesAsLongAsItsElementIsUsed) {
    const std::string source = particles + R"(heaviest() -> Particle :=
    ps := [at(1, 2), at(3, 4)]
    return ps[1]
position() -> Vec2 :=
    ps := [at(1, 2), at(3, 4)]
    return ps[0].position
chosen(first: bool) -> f64 :=
    ps := [at(1, 2)]
    qs := [at(3, 4)]
    return weight(if first then ps[0] else qs[0])
print(heaviest().mass, position().x, chosen(true), chosen(false))
ps := [at(5, 6)]
print(weight(ps[0]))
print(weight([at(7, 8)][0]))
qs := [ps[0], at(9, 9)]
print(qs[0])
rs := [at(1, 1)]
print(rs[0].move(Vec2(2, 0)))
ts := [(1.5, 2)]
double(ts[0][0])
)";
    CHECK_EQUAL(outputAtEveryLimit("structListLives", source), R"(4.0 1.0 20.0 40.0
60.0
80.0
Particle(position = Vec2(x = 5.0, y = 0.0), mass = 6.0, alive = true, kind = 3)
3.0
)");
}

TEST(aListOfTuplesWorksAsOneOfStructs) {
    const std::string source = R"(pairs := [(1, 2.5), (3, 4)]
pairs.append((5, 6))
pairs[0][1] += 1
print(pairs[0], pairs[last][1], pairs.len())
named: List[(low: f64, high: f64)] = [(low := 1, high := 2)]
named[0].high = 9
low, high := named[0]
print(low, high)
total := 0.0
for pair in pairs do
    total += pair[1]
print(total)
marks: List[(bool, u8)] = []
marks.append((true, 7))
print(marks[0])
)";
    CHECK_EQUAL(outputAtEveryLimit("tupleList", source), "(1, 3.5) 6.0 3\n1.0 9.0\n13.5\n(true, 7)\n");
}

// A struct's checks run again after a change through the list, and a position outside it stops the program.
TEST(aChangeInAListIsChecked) {
    const std::string bounds = R"(Bounds := struct
    low: f64
    high: f64
    check low <= high

bs := [Bounds(1, 2)]
bs[0].low = 1.5
print(bs[0].low)
)";
    const ProgramRun broken = buildAndRun("structListCheck", bounds + "bs[0].low = 3\n");
    CHECK_EQUAL(broken.output, "1.5\n");
    CHECK_EQUAL(broken.exitCode, runtimeErrorExitCode);
    CHECK(broken.errors.contains("low <= high"));
    const ProgramRun outside = buildAndRun("structListOutside", bounds + "i := 1\nbs[i].low = 0\n");
    CHECK_EQUAL(outside.exitCode, runtimeErrorExitCode);
    CHECK(outside.errors.contains(":10:3"));
}
