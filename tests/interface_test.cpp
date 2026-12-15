#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"

// Interfaces (docs/design/interfaces.md), `interface` in every name.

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
    for _ in 0 ..< times do thing.step(0.5)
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

middle[T: Adds](a: T, b: T) := (a + b) * 0.5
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

// Everything asked for may be used, a written number too, and handed on to functions asking for no more.
TEST(interfaceCheckAllowsWhatIsAskedFor) {
    const ProgramRun run = buildAndRun("interfaceCheckAllows", R"(Numeric := interface
    (a: ThisType) + (b: ThisType) -> ThisType
    (a: ThisType) * (b: ThisType) -> ThisType
    (a: ThisType) ^ (n: i64) -> ThisType
    (a: ThisType) == (b: ThisType) -> bool
    writtenWhole -> ThisType

Halves := interface
    (a: ThisType) * (b: ThisType) -> ThisType
    writtenDecimal -> ThisType

double(x: Numeric) := 2 * x
half(x: Halves) := 0.5 * x * 1
square(x: Numeric) := x^2 + 1
quad(x: Numeric) := double(double(x))
tests(x: Numeric) := (1 == x, x != 1, x == x == 1, (x, 2) == (x, 2))
early(x: Numeric) :=
    if x == 0 then return 0
    const one := 1 -> i64
    return x + x

print(double(3), double(0.5), half(3.0), square(3), square(1.5), quad(2))
print(tests(1), tests(2.0), early(0.0), early(4))
)");
    CHECK_EQUAL(run.output, R"(6 1.0 1.5 10 3.25 8
(true, false, true, true) (false, true, false, true) 0.0 8
)");
}

// `print` takes anything; untyped helpers work; what a function gives is worked out from what it is given.
TEST(interfaceCheckFollowsCalls) {
    const ProgramRun run = buildAndRun("interfaceCheckFollows", R"(HasArea := interface
    area(self) -> f64

Circle := struct
    radius: f64
    area(self) := 3 * self.radius^2

same(shape: HasArea) := shape
pair(a: HasArea, b: HasArea) := (b, a)
helper(x) := (x, x.area())
swapped[T, U](a: T, b: U, again: bool) -> (U, T) :=
    if again then
        c, d := swapped(b, a, false)
        return (d, c)
    return (b, a)
turned[T, U](a: T, b: U) -> (T, U) := swapped(b, a, false)
show(shape: HasArea, times: i64 = 2, total = shape.area()) :=
    copy, area := helper(same(shape))
    print(pair(shape, copy)[1].area() * times, area, total)
    print(shape, (shape, 1))
    print(shape, decimals = 1)
late(shape: HasArea) := later(shape).area()
later(shape: HasArea) := pair(shape, Circle(1))[1]

show(Circle(1))
print(swapped(1, 2.5, true), turned(true, 2), late(Circle(2)))
)");
    CHECK_EQUAL(run.output, R"(6.0 3.0 3.0
Circle(radius = 1.0) (Circle(radius = 1.0), 1)
Circle(radius = 1.0)
(2.5, 1) (true, 2) 12.0
)");
}

// The check makes nothing of its own: a function only it calls leaves no function in the program.
TEST(interfaceCheckAddsNothingToTheProgram) {
    const std::string program = R"(HasArea := interface
    area(self) -> f64
helper(x) := (x, twice(2))
twice(x) := 2 * x
show(shape: HasArea, k = 1) := helper(shape)
calls(shape: HasArea) := show(shape)
print(1)
)";
    auto front = runFrontEnd(program);
    CHECK(front->collector.empty());
    CHECK_EQUAL(front->program.functions.size(), 1U);
}

// Recursion, through an untyped function too; methods, defaults left out, loops and `mut`, all on what is asked for.
TEST(interfaceCheckGoesThroughTheRest) {
    const ProgramRun run = buildAndRun("interfaceCheckRest", R"(HasArea := interface
    area(self) -> f64
Adds := interface
    (a: ThisType) + (b: ThisType) -> ThisType
    writtenWhole -> ThisType
Box := struct
    side: f64
    depth: f64 = 2 * side
    area(self) := self.side * self.depth
    plus[T: Adds](self, x: T, y: T) := (x + y, self.side)
    against(self, other: HasArea) := self.area() - other.area()
countDown(shape: HasArea, n: i64) :=
    if n == 0 then return shape.area()
    return countDown(shape, n - 1)
ping(x: HasArea, n: i64) :=
    if n == 0 then return (x, n)
    return pong(x, n - 1)
pong(y, n) :=
    if n == 0 then return (y, n)
    return ping(y, n - 1)
made(shape: HasArea) := Box(shape.area()).area() + Box(1).against(shape)
grown[T: Adds](a: T) := Box(1).plus(a, 1)
fill(x: HasArea, k = 2, b = Box(k)) := b.against(x) + k
useFill(x: HasArea) := fill(x) + fill(x, 3) + fill(b = Box(1), x = x)
total[T: Adds](a: T, n: i64) :=
    sum: T = 0
    for i in 0 ..< n do
        if i == 2 then continue
        sum += a
    return sum
swap[T](a: mut T, b: mut T) := a, b = b, a
swapAll[T: Adds](a: mut T, b: mut T) :=
    swap(a, b)
    a += 1
    c, (d, _) := a, (b, 3)
    b = c + d
print(countDown(Box(2), 3), ping(Box(1), 3), made(Box(1)), grown(2), grown(2.5))
print(useFill(Box(1)), total(2, 5), total(0.5, 3))
x := 1
y := 5
swapAll(x, y)
print(x, y)
)");
    CHECK_EQUAL(run.output, R"(8.0 (Box(side = 1.0, depth = 2.0), 0) 8.0 (3, 1.0) (3.5, 1.0)
29.0 8 1.0
6 7
)");
}
