#include "test.h"

#include "build_helpers.h"

// Embedding (docs/design/embedding.md): a field written `use motion: Body` lends its struct Body's fields and methods.

namespace {

const std::string bodies = R"(Vec2 := struct
    x: f64
    y: f64

Body := struct
    position: Vec2
    velocity: Vec2
    step(self: mut, dt: f64) :=
        self.position.x += dt * self.velocity.x
        self.position.y += dt * self.velocity.y
    speedSquared(self) := self.velocity.x^2 + self.velocity.y^2

Ball := struct
    use motion: Body
    radius: f64

)";

} // namespace

// The part is an ordinary field; its fields are read and changed as the ball's own.
TEST(aLentFieldIsReadAndChangedThroughTheBall) {
    const ProgramRun run = buildAndRun("lentFields", bodies + R"(b := Ball(Body(Vec2(0, 5), Vec2(2, 0)), 0.5)
print(b.position, b.radius)
b.position.x = 3
b.velocity = Vec2(1, 1)
print(b.motion.position.x, b.velocity.y)
print(b)
)");
    CHECK_EQUAL(run.output, R"(Vec2(x = 0.0, y = 5.0) 0.5
3.0 1.0
Ball(motion = Body(position = Vec2(x = 3.0, y = 5.0), velocity = Vec2(x = 1.0, y = 1.0)), radius = 0.5)
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// A lent method sees only the part; one taking `self: mut` changes the part inside the ball.
TEST(aLentMethodIsCalledOnTheBall) {
    const ProgramRun run = buildAndRun("lentMethods", bodies + R"(b := Ball(Body(Vec2(0, 0), Vec2(3, 4)), 0.5)
print(b.speedSquared())
b.step(0.5)
print(b.position)
grow(b)
print(b.position.x)

grow(c: mut Ball) := c.step(1)
)");
    CHECK_EQUAL(run.output, "25.0\nVec2(x = 1.5, y = 2.0)\n4.5\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// The struct's own name wins over a lent one, which stays reachable through the part (the user's rule).
TEST(theStructsOwnNameWinsOverALentOne) {
    const ProgramRun run = buildAndRun("ownNameWins", R"(Body := struct
    position: f64
    label: i64 = 1
    describe(self) := self.label

Ball := struct
    use motion: Body
    label: i64 = 2
    describe(self) := 10 * self.label

b := Ball(Body(0.0))
print(b.label, b.motion.label)
print(b.describe(), b.motion.describe())
)");
    CHECK_EQUAL(run.output, "2 1\n20 1\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// A part's own part lends through it too: what `b.motion.x` reaches, `b.x` reaches.
TEST(aPartsOwnPartLendsThroughIt) {
    const ProgramRun run = buildAndRun("lentTwoDeep", R"(Point := struct
    x: f64
    shifted(self, d: f64) := self.x + d

Body := struct
    use at: Point
    mass: f64

Ball := struct
    use motion: Body
    radius: f64

b := Ball(Body(Point(2), 3), 0.5)
b.x += 1
print(b.x, b.mass, b.shifted(10), b.motion.at.x)
)");
    CHECK_EQUAL(run.output, "3.0 3.0 13.0 3.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Two parts lending one name: each stays reachable through its part, and names only one lends work alone.
TEST(aNameTwoPartsLendIsReachedThroughEach) {
    const ProgramRun run = buildAndRun("twoPartsLend", R"(Body := struct
    position: f64
    velocity: f64

Circle := struct
    position: f64
    radius: f64

Ball := struct
    use motion: Body
    use shape: Circle

b := Ball(Body(1, 2), Circle(3, 4))
print(b.velocity, b.radius, b.motion.position, b.shape.position)
)");
    CHECK_EQUAL(run.output, "2.0 4.0 1.0 3.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Lent methods and fields count for interfaces (the user's rule): a lent method takes the part as its `self`.
TEST(lentMethodsAndFieldsFitAnInterface) {
    const ProgramRun run = buildAndRun("lentFits", R"(HasArea := interface
    area(self) -> f64
    scaled(self, k: f64) -> f64

Placed := interface
    x: f64

Circle := struct
    radius: f64
    area(self) := 3 * self.radius^2
    scaled(self, k: f64) := k * self.area()

Spot := struct
    use at: Point
    use shape: Circle
    implements HasArea, Placed

Point := struct
    x: f64

total(a: HasArea, b: HasArea) := a.area() + b.scaled(10)
placeOf(p: Placed) := p.x

s := Spot(Point(4), Circle(1))
print(total(s, Circle(2)), placeOf(s))
)");
    CHECK_EQUAL(run.output, "123.0 4.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Building names lent fields directly, or the whole part (the user's rule); a part's left-out fields take its
// defaults, and a part's part lends through it.
TEST(aStructIsBuiltByItsLentFields) {
    const ProgramRun run = buildAndRun("builtByLent", R"(Point := struct
    x: f64
    y: f64 = 9

Body := struct
    use at: Point
    mass: f64
    velocity: f64 = 0

Ball := struct
    use motion: Body
    radius: f64

print(Ball(x = 1, mass = 2, radius = 3))
print(Ball(radius = 3, velocity = 5, mass = 2, y = 4, x = 1))
print(Ball(motion = Body(Point(1, 2), mass = 6), radius = 3))
print(Ball(Body(at = Point(7), mass = 1), 2))
)");
    CHECK_EQUAL(run.output,
                R"(Ball(motion = Body(at = Point(x = 1.0, y = 9.0), mass = 2.0, velocity = 0.0), radius = 3.0)
Ball(motion = Body(at = Point(x = 1.0, y = 4.0), mass = 2.0, velocity = 5.0), radius = 3.0)
Ball(motion = Body(at = Point(x = 1.0, y = 2.0), mass = 6.0, velocity = 0.0), radius = 3.0)
Ball(motion = Body(at = Point(x = 7.0, y = 9.0), mass = 1.0, velocity = 0.0), radius = 2.0)
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// A part with the struct's blank takes its kind from the lent fields given, as `Pair(1.5, 4)` would.
TEST(aPartWithABlankIsBuiltByItsLentFields) {
    const ProgramRun run = buildAndRun("lentBlank", R"(Pair[T] := struct
    low: T
    high: T

Box[T] := struct
    use limits: Pair[T]
    label: i64

print(Box(low = 1.5, high = 4, label = 7))
print(Box[f32](low = 1, high = 2, label = 0))
print(Box(label = 3, high = 2, low = 1).high)
)");
    CHECK_EQUAL(run.output, R"(Box(limits = Pair(low = 1.5, high = 4.0), label = 7)
Box(limits = Pair(low = 1.0, high = 2.0), label = 0)
2
)");
    CHECK_EQUAL(run.exitCode, 0);
}

// Each named value is worked out once, in the order written, as any call's arguments.
TEST(lentFieldsAreWorkedOutInTheOrderWritten) {
    const ProgramRun run = buildAndRun("lentOrder", R"(Body := struct
    position: f64
    mass: f64

Ball := struct
    use motion: Body
    radius: f64

said(n: f64) -> f64 :=
    print(n)
    return n

b := Ball(radius = said(1), mass = said(2), position = said(3))
print(b.position, b.mass, b.radius)
)");
    CHECK_EQUAL(run.output, "1.0\n2.0\n3.0\n3.0 2.0 1.0\n");
    CHECK_EQUAL(run.exitCode, 0);
}
