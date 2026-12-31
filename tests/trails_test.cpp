#include "test.h"

#include "animation_helpers.h"

#include <algorithm>
#include <sstream>
#include <string>

// The trails that an animation's circles and dots leave (docs/architecture/animate.md), never shown.

namespace {

// Of what is drawn, only the trails: a line's two ends and its radius, then the colour that they are drawn in.
std::string trailsDrawnBy(const std::string& testName, const std::string& program) {
    std::istringstream drawn(drawnBy(testName, program));
    std::string trails;
    for (std::string line; std::getline(drawn, line);) {
        const auto spaces = std::ranges::count(line, ' ');
        if (spaces == 4 || spaces == 2) {
            trails += line + "\n";
        }
    }
    return trails;
}

// 100 pixels to a unit, a quarter of the simulation's time each picture.
const std::string quarters = R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 200, height = 100, framesPerSecond = 1000, speed = 250)
add(mut m: f64) := m += 0.25
moved := 0.0
)";

} // namespace

// Before the shape, so below it, a pixel thick and the shape's colour drawn towards the background.
TEST(aTrailIsDrawnBelowItsShape) {
    const std::string drawn = drawnBy("trailBelow", quarters + R"(
show(m: f64) := circle((m, 0.5), 0.1, (200, 100, 0), trail = 1)
animate(moved, add, show, settings, until = m => m >= 0.5, time = m => m)
)");
    CHECK_EQUAL(drawn, R"(0.0 0.0 200.0 100.0 0 0 0
0.0 0.0 200.0 100.0
86 43 0
0.0 0.0 200.0 100.0
0.0 50.0 0.0 50.0 10.0 200 100 0
1000.0
0.0 0.0 200.0 100.0 0 0 0
0.0 0.0 200.0 100.0
0.0 50.0 25.0 50.0 0.5
86 43 0
0.0 0.0 200.0 100.0
25.0 50.0 25.0 50.0 10.0 200 100 0
1000.0
0.0 0.0 200.0 100.0 0 0 0
0.0 0.0 200.0 100.0
0.0 50.0 25.0 50.0 0.5
25.0 50.0 50.0 50.0 0.5
86 43 0
0.0 0.0 200.0 100.0
50.0 50.0 50.0 50.0 10.0 200 100 0
1000.0
-1
)");
}

// As long as was said, in the simulation's own time: its oldest end lies within a step.
TEST(aTrailShowsOnlyItsNewestPart) {
    const std::string trails = trailsDrawnBy("trailNewest", quarters + R"(
show(m: f64) := circle((m, 0.5), 0.1, ink, trail = 0.375)
animate(moved, add, show, settings, until = m => m >= 0.75, time = m => m)
)");
    CHECK_EQUAL(trails, R"(110 0 0
0.0 50.0 25.0 50.0 0.5
110 0 0
12.5 50.0 25.0 50.0 0.5
25.0 50.0 50.0 50.0 0.5
110 0 0
37.5 50.0 50.0 50.0 0.5
50.0 50.0 75.0 50.0 0.5
110 0 0
)");
}

// To the right, then up, in steps of 1/256: a straight stretch is one line where nothing of it is ever left out.
TEST(aTrailOfTheWholeRunIsThinned) {
    const std::string trails = trailsDrawnBy("trailWhole", R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 200, height = 100, framesPerSecond = 1000, speed = 1000)
add(mut m: f64) := m += 1 / 256
moved := 0.0
show(m: f64) := circle(if m < 0.5 then (m, 0.0) else (0.5, m - 0.5), 0.1, ink, trail = inf)
animate(moved, add, show, settings, until = m => m >= 1, time = m => m)
)");
    CHECK_EQUAL(trails, R"(110 0 0
0.0 100.0 50.0 100.0 0.5
50.0 100.0 50.0 50.0 0.5
110 0 0
)");
}

// One that ends is cut within a piece, by its time, so no piece is longer than 1/32 of it: else a falling ball's trail,
// one straight line, would end where a ball at an even speed was.
TEST(aFallingBallsTrailEndsWhereItWas) {
    const std::string trails = trailsDrawnBy("trailFalling", R"(
settings := AnimationSettings(x = 0 .. 1, y = -4 .. 0, width = 100, height = 400, framesPerSecond = 1000, speed = 2000)
add(mut t: f64) := t += 1 / 256
fallen := 0.0
show(t: f64) := circle((0.5, -t²), 0.1, ink, trail = 1)
animate(fallen, add, show, settings, until = t => t >= 2, time = t => t)
)");
    // A second ago it had fallen 1, and now 4.
    CHECK(trails.starts_with("110 0 0\n50.0 100.0 50.0 "));
    CHECK(trails.ends_with(" 50.0 400.0 0.5\n110 0 0\n"));
    CHECK_EQUAL(std::ranges::count(trails, '\n'), 34);
}

// `draw` is asked after every step, so a trail is as smooth however fast it plays; with none, once a picture.
TEST(aTrailIsAskedForAtEveryStep) {
    const ProgramRun run = animated("trailAsked", counting + R"(
drawTrail(c: Counter) :=
    print(c.steps)
    return circle((0, 0), 0.5, trail = 1)
animate(counter, stepCounter, drawTrail, settings, until = c => c.steps >= 3)
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 9)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n1\n2\n3\n3\n3\n9\n");
}

// 60 steps are one of its time then, as for the animation itself: 15 steps, a quarter, of which it shows the newest 6.
TEST(aTrailWithoutAClockCountsSixtySteps) {
    const std::string start = R"(
settings := AnimationSettings(x = 0 .. 60, y = 0 .. 60, width = 60, height = 60, framesPerSecond = 1000, speed = 250)
add(mut n: i64) := n += 1
number := 0
show(n: i64) := circle((n, 0), 1, ink, trail = 0.1)
)";
    std::string clockless = start + "animate(number, add, show, settings, until = n => n >= 15)\n";
    std::istringstream drawn(toldBy("trailClockless", clockless, toldFunctions, false, false));
    std::string firstPiece;
    std::string lastPiece;
    for (std::string line; std::getline(drawn, line);) {
        if (std::ranges::count(line, ' ') == 4) {
            firstPiece = firstPiece.empty() ? line : firstPiece;
            lastPiece = line;
        }
    }
    CHECK(firstPiece.starts_with("9.0 60.0 "));
    CHECK(lastPiece.ends_with(" 15.0 60.0 0.5"));
}

// Colours that follow each other alike are drawn as one, so crossing trails look as one does.
TEST(eachShapeHasATrailOfItsOwn) {
    const std::string trails = trailsDrawnBy("trailEach", quarters + R"(
show(m: f64) :=
    lanes := [0.0, 0.5]
    return [
        circle((m, 1), 0.1, (100, 100, 100), trail = 1),
        circle((m, 0.5), 0.1, ink),
        dots(lanes, y => (m, y), color = (0, 200, 0), trail = 0.125),
        dots(lanes, y => (y, m), trail = 1)
    ]
animate(moved, add, show, settings, until = m => true, time = m => m)
)");
    CHECK_EQUAL(trails, R"(43 43 43
0 86 0
110 110 110
0.0 0.0 25.0 0.0 0.5
43 43 43
12.5 100.0 25.0 100.0 0.5
12.5 50.0 25.0 50.0 0.5
0 86 0
0.0 100.0 0.0 75.0 0.5
50.0 100.0 50.0 75.0 0.5
110 110 110
)");
}

TEST(aTrailOnALightBackgroundIsPaler) {
    const std::string trails = trailsDrawnBy("trailLight", quarters + R"(
light := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 200, height = 100, framesPerSecond = 1000, speed = 250, background = (255, 255, 255))
animate(moved, add, m => circle((0, 0), 0.1, (200, 100, 0), trail = 1), light, until = m => true, time = m => m)
animate(moved, add, m => circle((0, 0), 0.1, trail = 1), light, until = m => true, time = m => m)
)");
    CHECK_EQUAL(trails, "231 188 145\n231 188 145\n145 145 145\n145 145 145\n");
}

// Whose trail is whose is known by the shapes' order alone, so with one more or one fewer they all start anew.
TEST(trailsStartAnewWhenTheNumberOfShapesChanges) {
    const std::string trails = trailsDrawnBy("trailFewer", quarters + R"(
places(m: f64) := if m < 0.5 then [0.0, 0.5] else [0.5]
show(m: f64) := dots(places(m), y => (m, y), color = ink, trail = 1)
animate(moved, add, show, settings, until = m => m >= 0.75, time = m => m)
)");
    CHECK_EQUAL(trails, R"(110 0 0
0.0 100.0 25.0 100.0 0.5
0.0 50.0 25.0 50.0 0.5
110 0 0
110 0 0
50.0 50.0 75.0 50.0 0.5
110 0 0
)");
}

TEST(aTrailHasAGapWhereItsShapeWasNowhere) {
    const std::string trails = trailsDrawnBy("trailGap", quarters + R"(
show(m: f64) := circle((if m == 0.5 then nan else m, 0.5), 0.1, ink, trail = 2)
animate(moved, add, show, settings, until = m => m >= 1, time = m => m)
)");
    CHECK(trails.ends_with(R"(
0.0 50.0 25.0 50.0 0.5
75.0 50.0 100.0 50.0 0.5
110 0 0
)"));
}

TEST(aSecondAnimationStartsWithNoTrail) {
    const std::string trails = trailsDrawnBy("trailTwice", quarters + R"(
show(m: f64) := circle((m, 0.5), 0.1, ink, trail = 1)
animate(moved, add, show, settings, until = m => true, time = m => m)
animate(moved, add, show, settings, until = m => true, time = m => m)
)");
    CHECK_EQUAL(trails, R"(110 0 0
0.0 50.0 25.0 50.0 0.5
110 0 0
110 0 0
25.0 50.0 50.0 50.0 0.5
110 0 0
)");
}

// Each in its own view, 200 pixels wide with 10 between them.
TEST(severalSimulationsKeepTheirTrailsApart) {
    const std::string trails = trailsDrawnBy("trailSeveral", R"(
settings := AnimationSettings(x = 0 .. 20, y = -10 .. 10, width = 410, height = 200, framesPerSecond = 1000, speed = 250)
add(mut m: f64) := m += 0.25
several := [0.0, 0.5]
show(m: f64) := circle((m, 0), 0.1, ink, trail = 1)
animateAll(several, add, show, settings, until = m => true, time = m => m)
)");
    CHECK_EQUAL(trails, R"(110 0 0
110 0 0
0.0 100.0 2.5 100.0 0.5
110 0 0
215.0 100.0 217.5 100.0 0.5
110 0 0
)");
}

TEST(aTrailOfNoLengthIsNoneAndANegativeOneStopsTheProgram) {
    const std::string trails = trailsDrawnBy("trailNone", quarters + R"(
animate(moved, add, m => circle((m, 0), 0.1, ink, trail = 0), settings, until = m => true, time = m => m)
)");
    CHECK_EQUAL(trails, "");
    const ProgramRun run = animated("trailNegative", R"(show(length: f64) := circle((0, 0), 0.1, trail = length)
made := show(-1)
animate(made, p => print(1), p => overlay([]), AnimationSettings(x = 0 .. 1, y = 0 .. 1))
)");
    CHECK(run.errors.starts_with("error at run time: check failed: trail >= 0\n"));
}
