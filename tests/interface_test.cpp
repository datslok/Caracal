#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

// Interfaces (docs/design/structs.md), `interface` in every name.

TEST(interfaceTakesEveryStructWithItsMethods) {
    const ProgramRun run = buildAndRun("interfaceTakes", R"(HasArea := interface
    area(self) -> f64

Circle := struct
    implements HasArea
    radius: f64

    area(self) := 3 * self.radius^2

Square := struct
    side: f64

    area(self) := self.side^2

show(shape: HasArea) := print(shape.area())
total(a: HasArea, b: HasArea) := a.area() + b.area()
show(Circle(1))
show(Square(2))
print(total(Circle(1), b = Square(2)))
)");
    CHECK_EQUAL(run.output, "3.0\n4.0\n7.0\n");
}

// The method changes the caller's own, through the interface; one that only looks fits where a change is allowed.
TEST(interfaceMethodMayChangeItsStruct) {
    const ProgramRun run = buildAndRun("interfaceChanges", R"(Steps := interface
    step(self: mut, dt: f64)
    time(self: mut) -> f64

Ball := struct
    implements Steps
    x: f64
    step(self: mut, dt: f64) := self.x += dt
    time(self) := self.x

Still := struct
    x: f64
    step(self, amount) := print(amount)
    time(self) := self.x

run(thing: mut Steps, times: i64 = 2) :=
    for _ in 0 ..< times: thing.step(0.5)
    print(thing.time())

b := Ball(1)
run(b)
run(b, 1)
print(b)
s := Still(7)
run(s)
)");
    CHECK_EQUAL(run.output, "2.0\n2.5\nBall(x = 2.5)\n0.5\n0.5\n7.0\n");
}

// Each place ThisType stands is the one type that fits; numbers fit by their built-in operators.
TEST(interfaceAsksForOperatorsOnThisType) {
    const ProgramRun run = buildAndRun("interfaceOperators", R"(Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType
    (a: ThisType) * (k: f64) -> ThisType
    -(a: ThisType) -> ThisType
    (a: ThisType) == (b: ThisType) -> bool

Flips := interface
    flipped(self) -> ThisType
    both(self, other: ThisType) -> (ThisType, f64)

Vec2 := struct
    implements Adds, Flips
    x: f64
    y: f64

    flipped(self) := Vec2(self.y, self.x)
    both(self, other: Vec2) := (other, self.x)

(a: Vec2) + (b: Vec2) := Vec2(a.x + b.x, a.y + b.y)
(a: Vec2) * (k: f64) := Vec2(a.x * k, a.y * k)
-(a: Vec2) := a * -1

middle(a: Adds, b: Adds) := (a + b) * 0.5
twice(a: Flips) := a.flipped().flipped()

print(middle(Vec2(0, 2), Vec2(4, 4)))
print(middle(1.0, 2.0))
print(twice(Vec2(1, 2)))
)");
    CHECK_EQUAL(run.output, "Vec2(x = 2.0, y = 3.0)\n1.5\nVec2(x = 1.0, y = 2.0)\n");
}

// A method's return type is worked out when the call needs it, wherever the struct is, and a default may fit too.
TEST(interfaceWaitsForAMethodsType) {
    const ProgramRun run = buildAndRun("interfaceWaits", R"(early() := areaOf()
earlyToo(side: f64) := areaOf(Wide(side))
print(early())
print(earlyToo(2))

areaOf(shape: HasArea = Wide(1)) := shape.area()

Wide := struct
    side: f64
    area(self) := self.half(2.0)
    half(self, k) := twiceOf(self.side) * k

twiceOf(x) := 2 * x

HasArea := interface
    area(self) -> f64
)");
    CHECK_EQUAL(run.output, "4.0\n8.0\n");
}

// A method taking an interface itself: whether the struct fits may come back to the same question.
TEST(interfaceMethodMayTakeItsOwnInterface) {
    const ProgramRun run = buildAndRun("interfaceRound", R"(Meets := interface
    meet(self, other: ThisType) -> i64

Cat := struct
    implements Meets
    lives: i64
    meet(self, other: Meets) -> i64 := self.lives

greet(a: Meets) := a.meet(a)
print(greet(Cat(9)))
)");
    CHECK_EQUAL(run.output, "9\n");
}

// A field asked for is read and changed where it lies; a named tuple's part is one too.
TEST(interfaceMayAskForAField) {
    const ProgramRun run = buildAndRun("interfaceField", R"(Vec2 := struct
    x: f64
    y: f64

HasPosition := interface
    position: Vec2
    name(self) -> i64

HasX := interface
    x: f64

Ball := struct
    implements HasPosition
    mass: f64
    position: Vec2
    name(self) := 7

show(thing: HasPosition) := print(thing.name(), thing.position)
moveHome(thing: mut HasPosition) := thing.position = Vec2(0, 0)
xOf(thing: HasX) := thing.x

b := Ball(1, Vec2(3, 4))
show(b)
moveHome(b)
show(b)
print(xOf(Vec2(5, 6)), xOf((x := 8.5, y := 1)))
)");
    CHECK_EQUAL(run.output, "7 Vec2(x = 3.0, y = 4.0)\n7 Vec2(x = 0.0, y = 0.0)\n5.0 8.5\n");
}
