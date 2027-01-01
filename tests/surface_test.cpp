#include "test.h"

#include "animation_helpers.h"
#include "runtime/picture.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// A coloured surface (docs/design/shapes.md): how a grid of numbers becomes dots, and what an animation asks for.

namespace {

constexpr std::uint32_t under = 0x204060;
constexpr double notANumber = std::numeric_limits<double>::quiet_NaN();
constexpr double infinite = std::numeric_limits<double>::infinity();

struct Look {
    double low;
    double high;
    bool isSmooth = true;
    double scale = 1;
    runtime::Box clip = runtime::everywhere;
};

// Each dot of a picture of that size, row by row, once the grid is drawn in the box.
std::vector<std::uint32_t> dotsOf(int width, int height, const std::vector<double>& numbers, int columns,
                                  const runtime::Box& box, const Look& look) {
    std::vector<std::uint32_t> dots(static_cast<std::size_t>(width) * height, under);
    const runtime::Grid grid = {
        .numbers = numbers.data(), .columns = columns, .rows = static_cast<int>(numbers.size()) / columns};
    runtime::drawGrid({.dots = dots.data(), .width = width, .height = height}, grid, box, look.scale,
                      {.low = look.low, .high = look.high, .isSmooth = look.isSmooth}, look.clip);
    return dots;
}

std::string inHex(const std::vector<std::uint32_t>& dots) {
    std::string text;
    for (const std::uint32_t dot : dots) {
        text += std::format("{:06X} ", dot);
    }
    return text;
}

// One row of numbers as blocks, each two dots wide and the first and the last cut in half.
std::string blocksOf(const std::vector<double>& numbers, double low, double high) {
    const int columns = static_cast<int>(numbers.size());
    const int width = 2 * (columns - 1);
    const runtime::Box box = {.left = 0, .top = 0, .right = static_cast<double>(width), .bottom = 1};
    return inHex(dotsOf(width, 1, numbers, columns, box, {.low = low, .high = high, .isSmooth = false}));
}

struct Color {
    double red;
    double green;
    double blue;
};

// The table in docs/design/shapes.md, straight.
Color colorFor(double number, double low, double high) {
    const double darkest = std::clamp(0.0, low, high);
    const double strongest = std::max(high - darkest, darkest - low);
    const double kept = std::clamp(number, low, high);
    const double part = strongest == 0 ? 0 : (kept - darkest) / strongest;
    const Color fire[] = {{0, 0, 0}, {150, 25, 10}, {255, 130, 20}, {255, 245, 190}};
    const Color ice[] = {{0, 0, 0}, {15, 50, 150}, {60, 170, 255}, {235, 250, 255}};
    const Color* colors = part < 0 ? ice : fire;
    const double place = 3 * std::abs(part);
    const int below = std::min(static_cast<int>(place), 2);
    const auto between = [&](double from, double to) { return from + (to - from) * (place - below); };
    return {.red = between(colors[below].red, colors[below + 1].red),
            .green = between(colors[below].green, colors[below + 1].green),
            .blue = between(colors[below].blue, colors[below + 1].blue)};
}

bool isNear(std::uint32_t dot, const Color& color) {
    return std::abs((dot >> 16) - color.red) <= 1 && std::abs((dot >> 8 & 0xFF) - color.green) <= 1 &&
           std::abs((dot & 0xFF) - color.blue) <= 1;
}

// 100 pixels to a unit, the state one more each picture.
const std::string counted = R"(
settings := AnimationSettings(x = 0 .. 2, y = 0 .. 1, width = 200, height = 100, framesPerSecond = 1000, speed = 1000)
add(mut m: f64) := m += 1
moved := 0.0
)";

// How each picture begins: its background, then the clip to its view.
const std::string pictureStart = "0.0 0.0 200.0 100.0 0 0 0\n0.0 0.0 200.0 100.0\n";

// A grid drawn over the whole view, as the told window prints it; what its colours cover and its smoothness follow.
const std::string wholeView = "-3 0.0 0.0 200.0 100.0 ";

// What the first picture holds after its start.
std::string firstPictureOf(const std::string& testName, const std::string& shape) {
    const std::string drawn = drawnBy(testName, counted + "show(m: f64) := " + shape + R"(
animate(moved, add, show, settings, until = m => true, time = m => m)
)");
    REQUIRE(drawn.starts_with(pictureStart));
    return drawn.substr(pictureStart.size(), drawn.find("1000.0\n") - pictureStart.size());
}

// Of what is drawn, only the grids.
std::string gridsDrawnBy(const std::string& testName, const std::string& program) {
    std::istringstream drawn(drawnBy(testName, program));
    std::string grids;
    for (std::string line; std::getline(drawn, line);) {
        grids += line.starts_with("-3 ") ? line + "\n" : "";
    }
    return grids;
}

} // namespace

// Fire above zero and ice below, at the points of the table.
TEST(aSurfacesColorsAreFireAndIce) {
    CHECK_EQUAL(blocksOf({-3, -2, -1, 0, 1, 2, 3}, -3, 3),
                "EBFAFF 3CAAFF 3CAAFF 0F3296 0F3296 000000 000000 96190A 96190A FF8214 FF8214 FFF5BE ");
}

// Black is zero, or the end nearest to it; the longer side goes to the strongest, and a number outside is as the end.
TEST(aSurfacesColorsCoverWhatZSays) {
    CHECK_EQUAL(blocksOf({280, 300}, 280, 300), "000000 FFF5BE ");
    CHECK_EQUAL(blocksOf({-300, -280}, -300, -280), "EBFAFF 000000 ");
    CHECK_EQUAL(blocksOf({-1, 3}, -1, 3), "0F3296 FFF5BE ");
    CHECK_EQUAL(blocksOf({200, 400}, 280, 300), "000000 FFF5BE ");
    CHECK_EQUAL(blocksOf({-1e300, 1e300}, 0, 3), "000000 FFF5BE ");
    CHECK_EQUAL(blocksOf({-3, -1}, -1, 3), "0F3296 0F3296 ");
}

// Nothing to tell apart: all black, as a surface at rest.
TEST(aSurfaceOfOneNumberIsBlack) {
    CHECK_EQUAL(blocksOf({0, 0}, 0, 0), "000000 000000 ");
    CHECK_EQUAL(blocksOf({5, 5}, 5, 5), "000000 000000 ");
}

// The numbers are blended, not their colours: halfway from ice to fire is zero.
TEST(betweenTwoPointsOfASurfaceIsTheNumberBetween) {
    const runtime::Box box = {.left = 0, .top = 0, .right = 3, .bottom = 1};
    CHECK_EQUAL(dotsOf(3, 1, {-3, 3}, 2, box, {.low = -3, .high = 3})[1], 0u);
}

// The first row at the bottom, the first and the last points on the edges, at any scale and place.
TEST(everyDotOfASurfaceIsAsItsPlaceSays) {
    std::mt19937 random(20270101);
    const auto between = [&random](double low, double high) { return low + (high - low) * (random() / 4294967296.0); };
    constexpr int width = 40;
    constexpr int height = 30;
    int wrong = 0;
    int drawn = 0;
    for (int round = 0; round < 300; ++round) {
        const int columns = 1 + static_cast<int>(random() % 7);
        const int rows = 1 + static_cast<int>(random() % 7);
        std::vector<double> numbers;
        for (int point = 0; point < columns * rows; ++point) {
            numbers.push_back(between(-3, 3));
        }
        const double left = between(-20, 25);
        const double top = between(-20, 20);
        const runtime::Box box = {
            .left = left, .top = top, .right = left + between(1, 40), .bottom = top + between(1, 40)};
        const Look look = {.low = -2,
                           .high = between(-1, 3),
                           .isSmooth = round % 2 == 0,
                           .scale = round % 3 == 0 ? 1.5 : 1.0,
                           .clip = {.left = 2, .top = 4, .right = 24, .bottom = 18}};
        const std::vector<std::uint32_t> dots = dotsOf(width, height, numbers, columns, box, look);
        const auto edge = [&look](double place) { return std::floor(place * look.scale + 0.5); };
        const auto isInside = [&](const runtime::Box& part, int column, int row) {
            return edge(part.left) <= column && column < edge(part.right) && edge(part.top) <= row &&
                   row < edge(part.bottom);
        };
        const auto numberAt = [&](int column, int row) { return numbers[row * columns + column]; };
        for (int dot = 0; dot < width * height; ++dot) {
            const int column = dot % width;
            const int row = dot / width;
            if (!isInside(box, column, row) || !isInside(look.clip, column, row)) {
                wrong += dots[dot] == under ? 0 : 1;
                continue;
            }
            ++drawn;
            const double x = ((column + 0.5) / look.scale - box.left) / (box.right - box.left);
            const double y = (box.bottom - (row + 0.5) / look.scale) / (box.bottom - box.top);
            const double across = std::clamp(x * (columns - 1), 0.0, columns - 1.0);
            const double up = std::clamp(y * (rows - 1), 0.0, rows - 1.0);
            double number = numberAt(static_cast<int>(across + 0.5), static_cast<int>(up + 0.5));
            if (look.isSmooth) {
                const int before = static_cast<int>(across);
                const int below = static_cast<int>(up);
                const int after = std::min(before + 1, columns - 1);
                const int above = std::min(below + 1, rows - 1);
                const double low = std::lerp(numberAt(before, below), numberAt(after, below), across - before);
                const double high = std::lerp(numberAt(before, above), numberAt(after, above), across - before);
                number = std::lerp(low, high, up - below);
            }
            wrong += isNear(dots[dot], colorFor(number, look.low, look.high)) ? 0 : 1;
        }
    }
    CHECK_EQUAL(wrong, 0);
    CHECK(drawn > 10000);
}

// What is under it is seen where there is no number; an endless one is as strong as any.
TEST(aPointThatIsNoNumberLeavesAGapInASurface) {
    CHECK_EQUAL(blocksOf({3, notANumber, 3}, 0, 3), "FFF5BE 204060 204060 FFF5BE ");
    CHECK_EQUAL(blocksOf({-infinite, infinite}, -3, 3), "EBFAFF FFF5BE ");
    const runtime::Box box = {.left = 0, .top = 0, .right = 4, .bottom = 1};
    CHECK_EQUAL(inHex(dotsOf(4, 1, {3, 3, notANumber}, 3, box, {.low = 0, .high = 3})), "FFF5BE FFF5BE 204060 204060 ");
    CHECK_EQUAL(inHex(dotsOf(4, 1, {infinite, infinite}, 2, box, {.low = 0, .high = 3})),
                "FFF5BE FFF5BE FFF5BE FFF5BE ");
    // Halfway between the two ends of everything.
    CHECK_EQUAL(inHex(dotsOf(1, 1, {-infinite, infinite}, 2, box, {.low = 0, .high = 3})), "000000 ");
}

TEST(aSurfaceOfNoSizeOrNoPlaceDrawsNothing) {
    const std::string nothing = "204060 204060 ";
    const auto drawnIn = [](const runtime::Box& box) {
        return inHex(dotsOf(2, 1, {3, 3}, 2, box, {.low = 0, .high = 3}));
    };
    CHECK_EQUAL(drawnIn({.left = 0, .top = 0, .right = 2, .bottom = 1}), "FFF5BE FFF5BE ");
    CHECK_EQUAL(drawnIn({.left = 2, .top = 0, .right = 0, .bottom = 1}), nothing);
    CHECK_EQUAL(drawnIn({.left = 0, .top = 1, .right = 2, .bottom = 1}), nothing);
    CHECK_EQUAL(drawnIn({.left = notANumber, .top = 0, .right = 2, .bottom = 1}), nothing);
}

// The numbers row by row, then where it lies, what its colours cover and whether it is smooth.
TEST(aSurfaceFillsTheViewUnlessToldWhereItLies) {
    const std::string numbers = "2 3\n1.0\n2.0\n3.0\n4.0\n5.0\n6.0\n";
    const std::string grid = "surface([[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]]";
    CHECK_EQUAL(firstPictureOf("surfaceFills", grid + ")"), numbers + wholeView + "1.0 6.0 1\n");
    CHECK_EQUAL(firstPictureOf("surfacePlaced", grid + ", x = 0.5 .. 1, y = 0.25 .. 1)"),
                numbers + "-3 50.0 0.0 100.0 75.0 1.0 6.0 1\n");
    CHECK_EQUAL(firstPictureOf("surfacePlacedAcross", grid + ", x = -1 .. 1)"),
                numbers + "-3 -100.0 0.0 100.0 100.0 1.0 6.0 1\n");
    CHECK_EQUAL(firstPictureOf("surfaceSaid", grid + ", z = -1 .. 2, smooth = false)"),
                numbers + wholeView + "-1.0 2.0 0\n");
}

TEST(aSurfaceOfAnythingTakesTheNumbersFromAFunction) {
    CHECK_EQUAL(firstPictureOf("surfaceValue", "surface([[(1.0, 2.0), (3.0, 4.0)]], p => p[0] * p[1])"),
                "2 1\n2.0\n12.0\n" + wholeView + "2.0 12.0 1\n");
    CHECK_EQUAL(firstPictureOf("surfaceWhole", "surface([[1, -1]], smooth = false)"),
                "2 1\n1.0\n-1.0\n" + wholeView + "-1.0 1.0 0\n");
}

// Left out, z grows to all the numbers shown so far and never shrinks.
TEST(aSurfacesZGrowsToWhatHasBeenShown) {
    const std::string grids = gridsDrawnBy("surfaceGrows", counted + R"(
show(m: f64) := surface([[if m == 1 then -5.0 else 1.0, if m == 2 then 3.0 else 2.0]])
animate(moved, add, show, settings, until = m => m >= 3, time = m => m)
)");
    CHECK_EQUAL(grids, wholeView + "1.0 2.0 1\n" + wholeView + "-5.0 2.0 1\n" + wholeView + "-5.0 3.0 1\n" + wholeView +
                           "-5.0 3.0 1\n");
}

// Known by their order; one not drawn for a while has forgotten nothing.
TEST(eachSurfaceHasAZOfItsOwn) {
    const std::string grids = gridsDrawnBy("surfaceEach", counted + R"(
show(m: f64) := if m == 1 then [surface([[1.0]])] else [surface([[m]]), surface([[10 - m]])]
animate(moved, add, show, settings, until = m => m >= 2, time = m => m)
)");
    CHECK_EQUAL(grids, wholeView + "0.0 0.0 1\n" + wholeView + "10.0 10.0 1\n" + wholeView + "0.0 1.0 1\n" + wholeView +
                           "0.0 2.0 1\n" + wholeView + "8.0 10.0 1\n");
}

TEST(severalSimulationsKeepTheirSurfacesZApart) {
    const std::string grids = gridsDrawnBy("surfaceSeveral", R"(
settings := AnimationSettings(x = 0 .. 20, y = 0 .. 20, width = 410, height = 200, framesPerSecond = 1000, speed = 1000)
add(mut m: f64) := m += 1
states := [0.0, 5.0]
animateAll(states, add, m => surface([[m]]), settings, until = m => m == 1 or m == 6, time = m => m)
)");
    CHECK_EQUAL(grids, R"(-3 0.0 0.0 200.0 200.0 0.0 0.0 1
-3 210.0 0.0 410.0 200.0 5.0 5.0 1
-3 0.0 0.0 200.0 200.0 0.0 1.0 1
-3 210.0 0.0 410.0 200.0 5.0 6.0 1
)");
}

TEST(whatIsNoNumberDoesNotStretchASurfacesZ) {
    CHECK(
        firstPictureOf("surfaceEndless", "surface([[1.0, inf, nan, -inf, 2.0]])").ends_with(wholeView + "1.0 2.0 1\n"));
    CHECK(firstPictureOf("surfaceNone", "surface([[nan]])").ends_with(wholeView + "0.0 0.0 1\n"));
}

// The last on top, in a list and in overlays inside overlays.
TEST(aSurfaceIsLaidAmongTheOtherShapesInTheirOrder) {
    const auto spot = [](const std::string& x) { return x + " 100.0 " + x + " 100.0 10.0 255 0 0\n"; };
    const auto grid = [](const std::string& number) {
        return "1 1\n" + number + "\n" + wholeView + number + " " + number + " 1\n";
    };
    const std::string functions = R"(spot(x: f64) := circle((x, 0), 0.1, ink)
flat(a: f64) := surface([[a]])
)";
    CHECK_EQUAL(firstPictureOf("surfaceListed", "[spot(0.1), flat(1), spot(0.2)]\n" + functions),
                spot("10.0") + grid("1.0") + spot("20.0"));
    const std::string laid = "overlay([spot(0.1), overlay([flat(1), spot(0.2), flat(2)]), flat(3), spot(0.3)])\n";
    CHECK_EQUAL(firstPictureOf("surfaceLaid", laid + functions),
                spot("10.0") + grid("1.0") + spot("20.0") + grid("2.0") + grid("3.0") + spot("30.0"));
}

// Trails lie below all other shapes, but a surface over them would hide them.
TEST(aTrailLiesOverTheSurfaceBelowItsShape) {
    const std::string drawn = drawnBy("surfaceTrail", counted + R"(
show(m: f64) := [surface([[1.0]]), circle((m, 0), 0.1, ink, trail = 5), surface([[2.0]])]
animate(moved, add, show, settings, until = m => true, time = m => m)
)");
    CHECK(drawn.ends_with(R"(1 1
1.0
-3 0.0 0.0 200.0 100.0 1.0 1.0 1
0.0 100.0 100.0 100.0 0.5
110 0 0
100.0 100.0 100.0 100.0 10.0 255 0 0
1 1
2.0
-3 0.0 0.0 200.0 100.0 2.0 2.0 1
1000.0
-1
)"));
}

TEST(aSurfaceWithoutPointsDrawsNothing) {
    for (const std::string rows : {"[]", "[[], []]"}) {
        const std::string program = counted + "rows: List[List[f64]] = " + rows + R"(
show(r: List[List[f64]]) := surface(r)
animate(rows, r => print(7), show, settings, until = r => true)
)";
        const std::string drawn = toldBy("surfaceEmpty", program, toldFunctions, false, false);
        CHECK(drawn.starts_with(pictureStart + "1000.0\n"));
    }
}

TEST(aSurfaceNoGridCanHaveStopsTheProgram) {
    const std::pair<std::string, std::string> wrong[] = {
        {"[[a, 2], [3]]", "rowsAreAsLong"},
        {"[[a], [2, 3]]", "rowsAreAsLong"},
        {"[[a]], x = 2 .. a", "x.start == inf or -inf < x.start < x.end < inf"},
        {"[[a]], y = a .. a", "y.start == inf or -inf < y.start < y.end < inf"},
        {"[[a]], z = a .. inf", "z.start == inf or -inf < z.start < z.end < inf"},
    };
    std::size_t number = 0;
    for (const auto& [arguments, check] : wrong) {
        const ProgramRun run =
            animated("surfaceWrong" + std::to_string(number++), "show(a: f64) := surface(" + arguments + R"()
made := show(1)
animate(made, p => print(1), p => overlay([]), AnimationSettings(x = 0 .. 1, y = 0 .. 1))
)");
        CHECK(run.errors.starts_with("error at run time: check failed: " + check + "\n"));
        CHECK(run.errors.find("called from program.car:2:9") != std::string::npos);
    }
}

// Over the real window, its numbers left as they are.
TEST(anAnimatedSurfaceRunsToItsEnd) {
    const ProgramRun run = animated("surfaceRuns", R"(rows := [[0.0, 1.0], [2.0, 3.0]]
double(mut r: List[List[f64]]) := r[1][1] *= 2
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, width = 100, height = 80, framesPerSecond = 1000, speed = 100)
animate(rows, double, r => [surface(r), surface(r, v => -v, smooth = false)], settings, until = r => r[1][1] > 20)
print(rows)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "[[0.0, 1.0], [2.0, 24.0]]\n");
}

TEST(aProgramMayHaveASurfaceOfItsOwn) {
    const ProgramRun run = animated("surfaceOwn", counting + R"(
surface(side: f64) := 6 * side²
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 1)
print(surface(2))
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n1\n24.0\n");
}
