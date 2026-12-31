#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "process_helpers.h"
#include "runtime/car_files.h"
#include "told_window.h"

#include <cstddef>
#include <span>
#include <string>
#include <utility>

// `animate` and its shapes (docs/architecture/animate.md), never shown. Frames are due 1,000 times a second, and
// `speed` is turned up to match, so no test waits.

namespace {

// Closed after so many pictures; 0 leaves it open.
pipeline::Settings unseen(int pictures = 0) {
    pipeline::Settings settings;
    settings.lower.showWindows = false;
    settings.lower.windowFrames = pictures;
    return settings;
}

// Something to animate that only counts, and says which of its states are drawn. 6 steps a picture without a clock.
const std::string counting = R"(Counter := struct
    steps: i64 = 0
stepCounter(mut c: Counter) := c.steps += 1
drawCounter(c: Counter) :=
    print(c.steps)
    return circle((0, 0), 0.5, (255, 0, 0))
settings := AnimationSettings(x = -1 .. 1, y = -1 .. 1, width = 100, height = 80, framesPerSecond = 1000, speed = 100)
counter := Counter()
)";

ProgramRun animated(const std::string& testName, const std::string& program, int pictures = 0) {
    return buildAndRun(testName, program, {}, unseen(pictures));
}

// What a program's animations ask the runtime to draw: animate.car itself as the program's own lines, over a window
// that prints.
std::string drawnBy(const std::string& testName, const std::string& program) {
    const std::span<const unsigned char> window = runtime::windowCar();
    const std::string files = toldText(std::string(window.begin(), window.end())) + "\n" +
                              toldText(bytesOf(repoFolder() / "src/runtime/animate.car"));
    const ProgramRun run = buildAndRun(testName, toldFunctions + files + "\n" + program);
    CHECK_EQUAL(run.errors, "");
    return run.output;
}

} // namespace

TEST(theFirstPictureShowsTheStateBeforeAnyStep) {
    const ProgramRun run = animated("animateFirst", counting + R"(
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 15)
print(true, counter.steps)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n6\n12\n15\ntrue 15\n");
}

TEST(aSecondAnimateGoesOnFromTheFirst) {
    const ProgramRun run = animated("animateTwice", counting + R"(
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 6)
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 8)
print(true, counter.steps)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n6\n6\n8\ntrue 8\n");
}

// Thrown up from the ground, a ball is at its end before it has moved.
TEST(untilIsAskedAfterAStepAndNeverBeforeTheFirst) {
    const ProgramRun run = animated("animateUntil", counting + R"(
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 0)
print(true, counter.steps)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n1\ntrue 1\n");
}

// 0.1 seconds a picture by its own clock, which steps of 1/256 have caught up with after 26, not 25.
TEST(aClockSaysHowManyStepsAPictureTakes) {
    const ProgramRun run = animated("animateClock", counting + R"(
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 52, time = c => c.steps / 256)
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 55, time = c => c.steps)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output.substr(0, 8), "0\n26\n52\n");
    // A clock of whole numbers, one for every 10 pictures, counted from where the first animation stopped.
    CHECK(run.output.substr(8).starts_with("52\n53\n53\n53\n"));
    CHECK(run.output.ends_with("55\n"));
}

TEST(anAnimatedPendulumMovesAsItsBareLoopDoes) {
    const ProgramRun run = animated("animatePendulum", R"(Pendulum := struct
    angle: f64
    speed: f64 = 0.0
    time: f64 = 0.0
    step(mut self, dt: f64) :=
        self.speed -= 9.81 * sin(self.angle) * dt
        self.angle += self.speed * dt
        self.time += dt
swing(p: Pendulum) :=
    bob := (sin(p.angle), -cos(p.angle))
    return overlay([line((0, 0), bob, color = (110, 110, 120)), circle(bob, 0.08, (230, 80, 70))])
settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, framesPerSecond = 1000, speed = 100)
shown := Pendulum(1.2)
bare := Pendulum(1.2)
animate(shown, p => p.step(0.001), swing, settings, until = p => p.time >= 1, time = p => p.time)
while bare.time < 1 do bare.step(0.001)
print(shown.angle == bare.angle, shown.time == bare.time)
animate(shown, p => p.step(0.001), swing, settings, until = p => p.time >= 2)
while bare.time < 2 do bare.step(0.001)
print(shown.angle == bare.angle, shown.time == bare.time)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "true true\ntrue true\n");
}

TEST(withNoUntilClosingIsTheEndAndTheProgramGoesOn) {
    const ProgramRun run = animated("animateEndless", counting + R"(
animate(counter, stepCounter, drawCounter, settings)
print(true, counter.steps)
)",
                                    3);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n6\n12\ntrue 12\n");
    CHECK_EQUAL(run.exitCode, 0ul);
}

// Nothing after it may run, as the numbers would be those of a run half done.
TEST(closedBeforeItsUntilTheProgramStops) {
    const ProgramRun run = animated("animateClosed", counting + R"(
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 1000)
print(true, counter.steps)
)",
                                    3);
    CHECK_EQUAL(run.errors, "the window was closed before the animation's `until` was true, so the program stops\n");
    CHECK_EQUAL(run.output, "0\n6\n12\n");
    CHECK_EQUAL(run.exitCode, 0ul);
}

// Closed as it ends, it ended.
TEST(closedAtItsLastPictureTheProgramGoesOn) {
    const ProgramRun run = animated("animateClosedLast", counting + R"(
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 12)
print(true, counter.steps)
)",
                                    3);
    CHECK_EQUAL(run.errors, "");
    CHECK(run.output.ends_with("true 12\n"));
}

// More than a program may have windows: each animation gives its own back.
TEST(aProgramMayAnimateManyTimes) {
    const ProgramRun run = animated("animateMany", counting + R"(
for i in 0 ..< 20 do animate(counter, stepCounter, c => overlay([]), settings, until = c => true)
print(counter.steps)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "20\n");
}

TEST(anUntilOfTheProgramsOwnByNameCountsAsOne) {
    const ProgramRun run = animated("animateNamedUntil", counting + R"(
isDone(c: Counter) := c.steps >= 1000
run(mut c: Counter, end: Counter -> bool, settings: AnimationSettings) :=
    animate(c, stepCounter, drawCounter, settings, until = end)
run(counter, isDone, settings)
print(true)
)",
                                    2);
    CHECK_EQUAL(run.output, "0\n6\n");
}

TEST(aStepThatLeavesTheClockStandingStopsTheProgram) {
    const ProgramRun run = animated("animateStuck", counting + R"(
animate(counter, stepCounter, drawCounter, settings, time = c => 1)
)");
    CHECK_EQUAL(run.output, "0\n");
    CHECK(run.errors.starts_with("error at run time: a step of the animation didn't move its `time` forward\n"));
    CHECK(run.errors.find("called from program.car:10:1") != std::string::npos);
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(aClockThatIsNoNumberStopsTheProgram) {
    const ProgramRun run = animated("animateNan", counting + R"(
animate(counter, stepCounter, drawCounter, settings, time = c => if c.steps < 3 then c.steps / 1000 else nan)
)");
    CHECK(run.errors.starts_with("error at run time: a step of the animation didn't move its `time` forward\n"));
}

// 2 by 1 in a window 100 by 100: 50 to a unit, 25 left empty above and below, where no shape reaches. Black, as no
// background is said.
TEST(aViewIsFittedWholeInTheMiddleOfTheWindow) {
    const std::string drawn = drawnBy("animateWide", R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 100, height = 100, framesPerSecond = 1000, speed = 50)
moved := 0
add(mut m: i64) := m += 1
shapes(m: i64) := overlay([circle((1, 0.5), 0.1, ink), line((0, 0), (2, 1), 2, (1, 2, 3))])
animate(moved, add, shapes, settings, until = m => m >= 1, time = m => m)
)");
    const std::string picture = R"(0.0 0.0 100.0 100.0 0 0 0
0.0 25.0 100.0 75.0
50.0 50.0 50.0 50.0 5.0 255 0 0
0.0 75.0 100.0 25.0 1.0 1 2 3
1000.0
)";
    CHECK_EQUAL(drawn, picture + picture + "-1\n");
}

// The same picture of something small, larger and huge, then in a window ten times as large: only the circle, whose
// radius is in the simulation's units, grows with the window.
TEST(aLinesThicknessIsInPixelsWhateverTheViewAndTheWindow) {
    const std::string drawn = drawnBy("animatePixels", R"(
told(reach: f64, size: i64) :=
    settings := AnimationSettings(x = 0 .. reach, y = 0 .. reach, width = size, height = size)
    start := (0.0, 0.0)
    end := (reach, reach)
    shapes := [line(start, end), line(start, end, 3), line(start, end, color = ink), line(start, end, 0.5, ink), circle(start, reach / 8, ink)]
    window := Window(size, size)
    fillBackground(window, settings)
    drawInView(window, shapes, settings, layOut(1, settings), 0)
told(0.0009765625, 100)
told(2, 100)
told(1099511627776, 100)
told(2, 1000)
)");
    const auto picture = [](const std::string& size, const std::string& radius) {
        const std::string line = "0.0 " + size + " " + size + " 0.0 ";
        const std::string corner = "0.0 " + size + " ";
        const std::string shapes = line + "1.0 255 255 255\n" + line + "1.5 255 255 255\n" + line + "1.0 255 0 0\n" +
                                   line + "0.25 255 0 0\n" + corner + corner + radius + " 255 0 0\n";
        const std::string whole = "0.0 0.0 " + size + " " + size;
        return whole + " 0 0 0\n" + whole + "\n" + shapes;
    };
    const std::string small = picture("100.0", "12.5");
    CHECK_EQUAL(drawn, small + small + small + picture("1000.0", "125.0"));
}

// Where the function says for each, in the list's order, and as large in a window ten times as large.
TEST(manyThingsAreDrawnAsDots) {
    const std::string drawn = drawnBy("animateDots", R"(
told(width: i64, height: i64) :=
    settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = width, height = height)
    heights := [0, 0.5]
    none: List[f64] = []
    shapes := [dots(heights, h => (2 * h, h)), dots(none, h => (h, h)), dots(heights, h => (h, 0), 8, ink), dots([(1, 0.5)], p => p, color = ink)]
    window := Window(width, height)
    fillBackground(window, settings)
    drawInView(window, shapes, settings, layOut(1, settings), 0)
told(100, 50)
told(1000, 500)
)");
    CHECK(drawn.starts_with(R"(0.0 0.0 100.0 50.0 0 0 0
0.0 0.0 100.0 50.0
0.0 50.0 0.0 50.0 1.5 255 255 255
50.0 25.0 50.0 25.0 1.5 255 255 255
0.0 50.0 0.0 50.0 4.0 255 0 0
25.0 50.0 25.0 50.0 4.0 255 0 0
50.0 25.0 50.0 25.0 1.5 255 0 0
0.0 0.0 1000.0 500.0 0 0 0
)"));
    CHECK(drawn.find("500.0 250.0 500.0 250.0 1.5 255 255 255\n") != std::string::npos);
    CHECK(drawn.find("250.0 500.0 250.0 500.0 4.0 255 0 0\n") != std::string::npos);
}

// Its outline only, from any two opposite corners, as thick as a line.
TEST(aBoxIsTheOutlineBetweenTwoCorners) {
    const std::string drawn = drawnBy("animateBox", R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 100, height = 50)
shapes := [box((0.5, 0), (2, 1)), box((2, 0), (0.5, 1), 4, ink), box((0, 0), (1, 1), color = ink)]
drawInView(Window(100, 50), shapes, settings, layOut(1, settings), 0)
)");
    CHECK_EQUAL(drawn, R"(0.0 0.0 100.0 50.0
25.0 50.0 100.0 50.0 1.0 255 255 255
100.0 50.0 100.0 0.0 1.0 255 255 255
100.0 0.0 25.0 0.0 1.0 255 255 255
25.0 0.0 25.0 50.0 1.0 255 255 255
100.0 50.0 25.0 50.0 2.0 255 0 0
25.0 50.0 25.0 0.0 2.0 255 0 0
25.0 0.0 100.0 0.0 2.0 255 0 0
100.0 0.0 100.0 50.0 2.0 255 0 0
0.0 50.0 50.0 50.0 1.0 255 0 0
50.0 50.0 50.0 0.0 1.0 255 0 0
50.0 0.0 0.0 0.0 1.0 255 0 0
0.0 0.0 0.0 50.0 1.0 255 0 0
)");
}

// The program's own structs, a place of its own type, and its own function saying where, asked once for each picture.
TEST(aGasIsDrawnInItsBox) {
    const ProgramRun run = animated("animateGas", R"(Vec2 := struct
    x: f64
    y: f64
Particle := struct
    position: Vec2
Gas := struct
    size: Vec2
    particles: List[Particle]
    step(mut self) :=
        for p in mut self.particles do p.position.x += 0.5
place(p: Particle) :=
    print(p.position.x, p.position.y)
    return p.position
drawGas(g: Gas) := [box((0, 0), g.size), dots(g.particles, p => p.position), dots(g.particles, place)]
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, framesPerSecond = 1000, speed = 100)
gas := Gas(Vec2(2, 1), [Particle(Vec2(0, 0.25)), Particle(Vec2(1, 0.5))])
animate(gas, g => g.step(), drawGas, settings, until = g => true)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0.0 0.25\n1.0 0.5\n0.5 0.25\n1.5 0.5\n");
}

TEST(aTallViewLeavesTheSidesEmpty) {
    const std::string drawn = drawnBy("animateTall", R"(
settings := AnimationSettings(x = -1 .. 1, y = -3 .. 1, width = 300, height = 200, framesPerSecond = 1000, speed = 50)
moved := 0
add(mut m: i64) := m += 1
animate(moved, add, m => circle((0, 0), 1, ink), settings, until = m => m >= 1, time = m => m)
)");
    CHECK(drawn.starts_with(R"(0.0 0.0 300.0 200.0 0 0 0
100.0 0.0 200.0 200.0
150.0 50.0 150.0 50.0 50.0 255 0 0
1000.0
)"));
}

// Under the shapes of every picture, and in what the view leaves of the window.
TEST(theBackgroundFillsTheWholeWindow) {
    const std::string drawn = drawnBy("animateBackground", R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 100, height = 100, framesPerSecond = 1000, speed = 50, background = (250, 240, 230))
moved := 0
add(mut m: i64) := m += 1
animate(moved, add, m => circle((1, 0.5), 0.1, ink), settings, until = m => m >= 1, time = m => m)
)");
    const std::string picture = R"(0.0 0.0 100.0 100.0 250 240 230
0.0 25.0 100.0 75.0
50.0 50.0 50.0 50.0 5.0 255 0 0
1000.0
)";
    CHECK_EQUAL(drawn, picture + picture + "-1\n");
}

// White on the background no one chose, which is black; a shape that says its colour keeps it,
// also one faded past black.
TEST(aShapeWithoutAColorIsWhite) {
    const std::string drawn = drawnBy("animateNoColor", R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 100, height = 50, framesPerSecond = 1000, speed = 50)
moved := 0
add(mut m: i64) := m += 1
shapes(m: i64) := [circle((1, 0.5), 0.1), line((0, 0), (2, 1)), circle((1, 0.5), 0.02, ink), circle((0, 0), 0.02, (-1, -1, -1))]
animate(moved, add, shapes, settings, until = m => m >= 1, time = m => m)
)");
    CHECK(drawn.starts_with(R"(0.0 0.0 100.0 50.0 0 0 0
0.0 0.0 100.0 50.0
50.0 25.0 50.0 25.0 5.0 255 255 255
0.0 50.0 100.0 0.0 1.0 255 255 255
50.0 25.0 50.0 25.0 1.0 255 0 0
0.0 50.0 0.0 50.0 1.0 -1 -1 -1
)"));
}

// The settings' colour stands where a shape says none, on any background.
TEST(theSettingsColorIsForShapesWithoutOne) {
    const std::string drawn = drawnBy("animateSettingsColor", R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 100, height = 50, framesPerSecond = 1000, speed = 50, background = (250, 240, 230), color = (10, 20, 30))
moved := 0
add(mut m: i64) := m += 1
shapes(m: i64) := [circle((1, 0.5), 0.1), line((0, 0), (2, 1)), circle((1, 0.5), 0.02, ink)]
animate(moved, add, shapes, settings, until = m => m >= 1, time = m => m)
)");
    CHECK(drawn.starts_with(R"(0.0 0.0 100.0 50.0 250 240 230
0.0 0.0 100.0 50.0
50.0 25.0 50.0 25.0 5.0 10 20 30
0.0 50.0 100.0 0.0 1.0 10 20 30
50.0 25.0 50.0 25.0 1.0 255 0 0
)"));
}

// By how bright the background looks, 299 parts of red, 587 of green and 114 of blue: black from the middle up.
TEST(onALightBackgroundAShapeWithoutAColorIsBlack) {
    const std::string drawn = drawnBy("animateLightBackground", R"(
told(background: (red: i64, green: i64, blue: i64)) :=
    print(shapeColor(AnimationSettings(x = 0 .. 1, y = 0 .. 1, background = background)))
told((255, 255, 255))
told((128, 128, 128))
told((127, 127, 127))
told((0, 255, 0))
told((255, 0, 0))
told((0, 0, 255))
told((255, 0, 255))
print(shapeColor(AnimationSettings(x = 0 .. 1, y = 0 .. 1, color = (0, 0, 0))))
)");
    const std::string black = "(red := 0, green := 0, blue := 0)\n";
    const std::string white = "(red := 255, green := 255, blue := 255)\n";
    CHECK_EQUAL(drawn, black + black + white + black + white + white + white + black);
}

TEST(settingsNoAnimationCanHaveStopTheProgram) {
    const std::string sides = "x = 0 .. 1, y = 0 .. 1";
    const std::pair<std::string, std::string> wrong[] = {
        {"x = 0 .. 1, y = a .. 0", "y.start < y.end < inf"},
        {"x = a .. 1, y = 0 .. 1", "x.start < x.end < inf"},
        {"x = 0 .. inf, y = 0 .. 1", "x.start < x.end < inf"},
        {sides + ", framesPerSecond = a - 1", "framesPerSecond > 0"},
        {sides + ", speed = a - 1", "speed > 0"},
    };
    std::size_t number = 0;
    for (const auto& [settings, check] : wrong) {
        const ProgramRun run =
            animated("animateSettings" + std::to_string(number++),
                     "start(a: f64) := AnimationSettings(" + settings +
                         ")\nmade := start(1.0)\nanimate(made, s => print(1), " "s => overlay([]), made)\n");
        CHECK(run.errors.starts_with("error at run time: check failed: " + check + "\n"));
        CHECK(run.errors.find("called from program.car:2:9") != std::string::npos);
    }
}

// 60 steps a second and 60 pictures, unless the settings say otherwise: two pictures after the first of each.
TEST(whatTheSettingsLeaveOutIsSixtyStepsASecond) {
    const ProgramRun run = animated("animateDefaults", R"(add(mut n: i64) := n += 1
n := 0
animate(n, add, n => overlay([]), AnimationSettings(x = 0 .. 1, y = 0 .. 1))
print(n)
animate(n, add, n => overlay([]), AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 30))
print(n)
animate(n, add, n => overlay([]), AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 30, speed = 2))
print(n)
)",
                                    3);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "2\n6\n14\n");
}

TEST(theClockMayStartBelowZeroButNeverRunBackwards) {
    const std::string clock = counting + R"(
shift(mut t: f64) := t += 0.0625
back(mut t: f64) := t -= 0.0625
t := -50.0
)";
    const ProgramRun run = animated("animateBelowZero", clock + R"(
animate(t, shift, t => overlay([]), settings, until = t => t >= -49.5, time = t => t)
print(t)
)",
                                    7);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "-49.5\n");
    const ProgramRun backwards =
        animated("animateBackwards", clock + "animate(t, back, t => overlay([]), settings, time = t => t)\n");
    CHECK(backwards.errors.starts_with("error at run time: a step of the animation didn't move its `time` forward\n"));
}

// Its answer would rest on a clock gone wrong.
TEST(theClockIsCheckedBeforeUntilIsAsked) {
    const ProgramRun run = animated("animateStuckLast", counting + R"(
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps == 4, time = c => clamp(c.steps, 0 .. 3))
)");
    CHECK(run.errors.starts_with("error at run time: a step of the animation didn't move its `time` forward\n"));
}

TEST(anAnimationsOverlaysInsideOverlaysKeepTheirOrder) {
    const std::string drawn = drawnBy("animateOverlays", R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, width = 100, height = 100, framesPerSecond = 1000, speed = 50)
moved := 0
add(mut m: i64) := m += 1
spot(x: f64) := circle((x, 0), 0.5, ink)
shapes(m: i64) := overlay([spot(0.1), overlay([spot(0.2), spot(0.3)]), spot(0.4)])
animate(moved, add, shapes, settings, until = m => true, time = m => m)
)");
    CHECK(drawn.starts_with(R"(0.0 0.0 100.0 100.0 0 0 0
0.0 0.0 100.0 100.0
10.0 100.0 10.0 100.0 50.0 255 0 0
20.0 100.0 20.0 100.0 50.0 255 0 0
30.0 100.0 30.0 100.0 50.0 255 0 0
40.0 100.0 40.0 100.0 50.0 255 0 0
)"));
}

// `draw` gives none, one or a list (docs/design/one-or-many.md), laid over each other in its order.
TEST(whatIsDrawnMayBeAListLaidOverEachOther) {
    const std::string settings = R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, width = 100, height = 100, framesPerSecond = 1000, speed = 50)
moved := 0
add(mut m: i64) := m += 1
spot(x: f64) := circle((x, 0), 0.5, ink)
)";
    const std::string end = "\nanimate(moved, add, shapes, settings, until = m => true, time = m => m)\n";
    const std::string first = "10.0 100.0 10.0 100.0 50.0 255 0 0\n";
    const std::string second = "20.0 100.0 20.0 100.0 50.0 255 0 0\n";
    const std::string start = "0.0 0.0 100.0 100.0 0 0 0\n0.0 0.0 100.0 100.0\n";
    const std::string shown = "1000.0\n";
    const std::string both = drawnBy("animateList", settings + "shapes(m) := [spot(0.1), spot(0.2)]" + end);
    CHECK(both.starts_with(start + first + second + shown));
    const std::string looped = drawnBy("animateLoopedList", settings + R"(shapes(m) :=
    all := []
    for i in 1 .. 2 do all.append(spot(i / 10))
    return all)" + end);
    CHECK_EQUAL(looped, both);
    const std::string mixed = drawnBy("animateMixed", settings + R"(shapes(m) -> Picture* :=
    if m == 1 then return []
    return spot(0.1))" + end);
    CHECK(mixed.starts_with(start + first + shown));
    // The second picture, after one step, is empty.
    CHECK_EQUAL(mixed.rfind(first), mixed.find(first));
}

// The program's own is moved, whatever it is and wherever it lies.
TEST(anythingThatChangesCanBeAnimated) {
    const ProgramRun run = animated("animateStates", counting + R"(
add(mut n: i64) := n += 1
grow(mut xs: List[i64]) := xs.append(xs.len())
next(mut p: (i64, i64)) := p = (p[1], p[0] + p[1])
xs := [0]
animate(xs, grow, xs => overlay([]), settings, until = xs => xs.len() >= 4)
pair := (0, 1)
animate(pair, next, p => overlay([]), settings, until = p => p[0] >= 5)
animate(counter.steps, add, n => overlay([]), settings, until = n => n >= 3)
animate(xs[1], add, n => overlay([]), settings, until = n => n >= 9)
animate(settings = settings, draw = n => overlay([]), step = add, state = xs[0], until = n => n >= 2)
print(xs, pair, counter.steps)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "[2, 9, 2, 3] (5, 8) 3\n");
}

TEST(aProgramsOwnPictureIsNotTheAnimations) {
    const ProgramRun run = animated("animateOwnPicture", R"(Picture := struct
    price: i64
overlay(a: i64, b: i64) := a + b
raise(mut p: Picture) := p.price = overlay(p.price, 1)
show(p: Picture) := circle((0, 0), 0.5, (255, 0, 0))
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1000, speed = 100)
mona := Picture(7)
animate(mona, raise, show, settings, until = p => p.price >= 9)
print(mona)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "Picture(price = 9)\n");
}

// The program's own come first, whatever they are; the ones animate.car uses stay its own.
TEST(aProgramsOwnNamesWinOverTheAnimations) {
    const ProgramRun run = animated("animateOwnNames", counting + R"(
const overlay := 7
box(dots: i64) := dots + 1
Window := struct
    panes: i64
Stroke := struct
    line: i64
    circle: i64 = line + 1
twice[Picture](line: Picture, circle: Picture = line) := circle
total(xs: List[i64]) :=
    line := 0
    for circle in xs do line += circle
    return line
line := 3
dots := 5
print(box(dots), overlay, Window(4).panes, Stroke(5).circle, twice(2.5), total([1, 2]), line, (circle => circle + 1)(8))
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 1)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "6 7 4 6 2.5 3 3 9\n0\n1\n");
}

TEST(aProgramMayHaveACircleOfItsOwnBesideAnimate) {
    const ProgramRun run = animated("animateOwnCircle", R"(circle(radius: f64) := 3 * radius²
line := struct
    length: f64
count := 0
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1000, speed = 100)
animate(count, add, n => overlay([]), settings, until = n => n >= 2)
print(count, circle(2), line(4).length)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "2 12.0 4.0\n");
}

// The defaults are worked out in animate.car, whatever the program calls by the same names.
TEST(aShapesDefaultsNeedNothingOfTheProgram) {
    const ProgramRun run = animated("animateOwnNoColor", R"(const noColor := 3
const defaultThickness := true
const defaultDotSize := true
count := 0
add(mut m: i64) := m += 1
shapes(n: i64) := [dots([n], n => (n, n)), box((0, 0), (1, 1)), line((0, 0), (1, 1)), circle((0.5, 0.5), 0.1), circle((0, 0), 0.1, color = (1, 2, 3))]
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1000, speed = 100)
animate(count, add, shapes, settings, until = n => n >= 2)
print(count, noColor, defaultThickness)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "2 3 true\n");
}

// A name only animate.car holds tells whether it was joined.
TEST(aProgramWithAnAnimateOfItsOwnIsNotGivenTheFile) {
    const auto isJoined = [](const std::string& program) {
        return runFrontEnd(program)->names.find("drawInView").has_value();
    };
    const std::string own = "animate(times: i64) :=\n    return times * 2\nprint(animate(21))\n";
    CHECK_EQUAL(animated("ownAnimate", own).output, "42\n");
    CHECK(!isJoined(own));
    CHECK(!isJoined("animate(times: i64) -> i64 := times * 2\nprint(animate(21))\n"));
    CHECK(!isJoined("const animate := 3\nprint(animate)\n"));
    CHECK(!isJoined("print(42)\n"));
    CHECK(isJoined("print(animate(21))\n"));
}

// A field or a method so called is no function of the program's.
TEST(aStructsAnimateLeavesTheBuiltInOne) {
    const ProgramRun run = animated("animateField", counting + R"(
Choice := struct
    animate: bool = true
if Choice().animate then animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 1)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n1\n");
}

// Each with a length of its own, so an end of its own.
const std::string severalCounting = R"(Counter := struct
    most: i64
    steps: i64 = 0
stepCounter(mut c: Counter) := c.steps += 1
drawCounter(c: Counter) :=
    print(c.most, c.steps)
    return circle((0, 0), 0.5, (255, 0, 0))
isDone(c: Counter) := c.steps >= c.most
settings := AnimationSettings(x = -1 .. 1, y = -1 .. 1, width = 100, height = 80, framesPerSecond = 1000, speed = 100)
counters := [Counter(8), Counter(3), Counter(12)]
)";

// 6 steps a picture. All are drawn in the list's order before any step and in every picture, a finished one too, and
// the last to end ends it all.
TEST(severalAreAnimatedEachToItsOwnEnd) {
    const ProgramRun run = animated("animateAllEnds", severalCounting + R"(
animateAll(counters, stepCounter, drawCounter, settings, until = isDone)
print(true, counters)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, R"(8 0
3 0
12 0
8 6
3 3
12 6
8 8
3 3
12 12
true [Counter(most = 8, steps = 8), Counter(most = 3, steps = 3), Counter(most = 12, steps = 12)]
)");
}

// Asked after a step, never before the first, as for one; a second animation goes on from there.
TEST(severalAnimatedAgainGoOnFromTheFirst) {
    const ProgramRun run = animated("animateAllTwice", severalCounting + R"(
animateAll(counters, stepCounter, c => overlay([]), settings, until = isDone)
animateAll(counters, stepCounter, c => overlay([]), settings, until = isDone)
print(counters[0].steps, counters[1].steps, counters[2].steps)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "9 4 13\n");
}

// 0.1 seconds a picture on every clock, wherever it starts: 26 steps of 1/256, 13 of 1/128 and 7 of 1/64.
TEST(severalKeepTheirOwnClocksTogether) {
    const ProgramRun run = animated("animateAllClocks", R"(Clock := struct
    dt: f64
    time: f64
    steps: i64 = 0
    step(mut self) :=
        self.time += self.dt
        self.steps += 1
show(c: Clock) :=
    print(c.steps)
    return overlay([])
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1000, speed = 100)
clocks := [Clock(1 / 256, 0), Clock(1 / 128, 50), Clock(1 / 64, -50)]
animateAll(clocks, c => c.step(), show, settings, time = c => c.time)
)",
                                    3);
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n0\n0\n26\n13\n7\n52\n26\n13\n");
}

TEST(aClockStandingStillAmongSeveralStopsTheProgram) {
    const ProgramRun run = animated("animateAllStuck", severalCounting + R"(
animateAll(counters, stepCounter, c => overlay([]), settings, time = c => if c.most == 3 then 1.0 else (c.steps * 1.0))
)");
    CHECK(run.errors.starts_with("error at run time: a step of the animation didn't move its `time` forward\n"));
    CHECK(run.errors.find("called from program.car:12:1") != std::string::npos);
}

// With an `until`, one that hasn't ended is enough to stop the program; with none, closing is the end.
TEST(severalClosedEarlyStopTheProgramOnlyWithAnUntil) {
    const ProgramRun stopped = animated("animateAllClosed", severalCounting + R"(
animateAll(counters, stepCounter, c => overlay([]), settings, until = isDone)
print(true)
)",
                                        2);
    CHECK_EQUAL(stopped.errors,
                "the window was closed before the animation's `until` was true, so the program stops\n");
    CHECK_EQUAL(stopped.output, "");
    CHECK_EQUAL(stopped.exitCode, 0ul);
    const ProgramRun endless = animated("animateAllEndless", severalCounting + R"(
animateAll(counters, stepCounter, c => overlay([]), settings)
print(counters[0].steps, counters[1].steps)
)",
                                        3);
    CHECK_EQUAL(endless.errors, "");
    CHECK_EQUAL(endless.output, "12 12\n");
}

// Three views 20 by 20, 10 pixels to a unit in two columns and a twentieth between them, the whole in the middle of a
// window 100 wider than it: left to right, then down. A shape is drawn within its own view's place alone.
TEST(severalAreLaidOutInTheListsOrder) {
    const std::string drawn = drawnBy("animateAllPlaces", R"(
settings := AnimationSettings(x = 0 .. 20, y = -10 .. 10, width = 510, height = 410, framesPerSecond = 1000, speed = 50)
moved := [1, 2, 3]
add(mut m: i64) := m += 1
animateAll(moved, add, m => circle((m, 0), 1, ink), settings, until = m => true, time = m => m)
)");
    CHECK(drawn.starts_with(R"(0.0 0.0 510.0 410.0 0 0 0
50.0 0.0 250.0 200.0
60.0 100.0 60.0 100.0 10.0 255 0 0
260.0 0.0 460.0 200.0
280.0 100.0 280.0 100.0 10.0 255 0 0
50.0 210.0 250.0 410.0
80.0 310.0 80.0 310.0 10.0 255 0 0
1000.0
)"));
}

// Worked out by a script trying every number of columns; of two as large, the fewer columns.
TEST(theNumberOfColumnsMakesTheViewsLargest) {
    const std::string drawn = drawnBy("animateAllColumns", R"(
told(across: f64, up: f64) :=
    settings := AnimationSettings(x = 0 .. across, y = 0 .. up)
    columns := []
    for count in [1, 2, 3, 4, 5, 12, 100] do columns.append(layOut(count, settings).columns)
    print(columns)
told(2, 1)
told(1, 3)
told(1, 1)
)");
    CHECK_EQUAL(drawn, "[1, 1, 2, 2, 2, 3, 10]\n[1, 2, 3, 4, 5, 6, 25]\n[1, 2, 3, 2, 3, 4, 13]\n");
}

TEST(oneOfAListIsDrawnAsOneAlone) {
    const std::string start = R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 300, height = 100, framesPerSecond = 1000, speed = 50)
add(mut m: i64) := m += 1
shapes(m: i64) := [box((0, 0), (2, 1)), dots([m], m => (m, 0.5))]
)";
    const std::string alone = drawnBy("animateAlone", start + R"(moved := 0
animate(moved, add, shapes, settings, until = m => m >= 2, time = m => m)
)");
    CHECK_EQUAL(drawnBy("animateAllOne", start + R"(moved := [0]
animateAll(moved, add, shapes, settings, until = m => m >= 2, time = m => m)
)"),
                alone);
}

// Nothing to show and nothing to wait for, with an `until` or without.
TEST(noneOfThemOpensNoWindow) {
    const std::string drawn = drawnBy("animateAllNone", R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1)
none: List[i64] = []
add(mut m: i64) := m += 1
animateAll(none, add, m => overlay([]), settings, until = m => true)
animateAll(none, add, m => overlay([]), settings)
print(none)
)");
    CHECK_EQUAL(drawn, "[]\n");
}

// A drum is a list itself.
TEST(eachOfSeveralMayBeAListItself) {
    const ProgramRun run = animated("animateAllLists", R"(grow(mut xs: List[i64]) := xs.append(xs.len())
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1000, speed = 100)
drums := [[0], [0, 1, 2]]
animateAll(drums, grow, xs => dots(xs, x => (x, x)), settings, until = xs => xs.len() >= 4)
print(drums)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "[[0, 1, 2, 3], [0, 1, 2, 3]]\n");
}

// Either name brings the file, unless the program defines it; one of its own leaves the other built in.
TEST(aProgramsOwnAnimateAllWins) {
    const auto isJoined = [](const std::string& program) {
        return runFrontEnd(program)->names.find("drawInView").has_value();
    };
    const std::string own = "animateAll(times: i64) :=\n    return times * 2\nprint(animateAll(21))\n";
    CHECK_EQUAL(animated("ownAnimateAll", own).output, "42\n");
    CHECK(!isJoined(own));
    CHECK(isJoined("print(animateAll(21))\n"));
    const ProgramRun both = animated("ownAnimateBesideAll", severalCounting + R"(
animate(times: i64) := times * 2
animateAll(counters, stepCounter, c => overlay([]), settings, until = isDone)
print(animate(21), counters[2].steps)
)");
    CHECK_EQUAL(both.errors, "");
    CHECK_EQUAL(both.output, "42 12\n");
}
