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
