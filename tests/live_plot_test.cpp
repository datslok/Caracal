#include "test.h"

#include "animation_helpers.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// The live plot beside an animation (docs/architecture/animate.md, "The live plot"), never shown.

namespace {

using Row = std::vector<double>;

// What the told window prints, a row a call; the calls it is asked are told apart by how many numbers they have.
constexpr std::size_t curveNumbers = 5;
constexpr std::size_t fadingNumbers = 6;
constexpr std::size_t strokeNumbers = 8;
const Row cleared = {-2};
const Row shown = {1};

std::vector<Row> rowsOf(const std::string& output) {
    std::vector<Row> rows;
    std::istringstream lines(output);
    for (std::string line; std::getline(lines, line);) {
        std::istringstream words(line);
        Row row;
        for (std::string word; words >> word;) {
            row.push_back(std::stod(word));
        }
        rows.push_back(row);
    }
    return rows;
}

// To a hundredth of a pixel, as places are worked out with rounded numbers.
bool isClose(const Row& actual, const Row& expected) {
    return std::ranges::equal(actual, expected, [](double a, double b) { return std::abs(a - b) < 0.01; });
}

void checkRows(const std::vector<Row>& actual, const std::vector<Row>& expected) {
    CHECK_EQUAL(actual.size(), expected.size());
    for (std::size_t index = 0; index < std::min(actual.size(), expected.size()); ++index) {
        CHECK_EQUAL(index, isClose(actual[index], expected[index]) ? index : expected.size());
    }
}

struct PlotPicture {
    bool isCleared = false;
    std::vector<Row> pieces;
};

std::vector<PlotPicture> picturesOf(const std::string& output) {
    std::vector<PlotPicture> pictures(1);
    for (const Row& row : rowsOf(output)) {
        if (row == cleared) {
            pictures.back().isCleared = true;
        } else if (row.size() == curveNumbers || row.size() == fadingNumbers) {
            pictures.back().pieces.push_back(row);
        } else if (row == shown) {
            pictures.emplace_back();
        }
    }
    // What follows the last picture is the window's closing.
    pictures.pop_back();
    return pictures;
}

// Something that only counts, one step a picture, its view 1 by 1. One picture a second, which the told window doesn't
// wait for, so only the first has an empty plot.
const std::string counts = R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1)
moved := 0
)";

double distanceTo(const Row& piece, double x, double y) {
    const double wide = piece[2] - piece[0];
    const double tall = piece[3] - piece[1];
    const double size = wide * wide + tall * tall;
    const double part = size > 0 ? ((x - piece[0]) * wide + (y - piece[1]) * tall) / size : 0;
    const double along = std::clamp(part, 0.0, 1.0);
    return std::hypot(x - piece[0] - along * wide, y - piece[1] - along * tall);
}

} // namespace

// The numbers worked out by a script. The first picture's plot is empty.
TEST(aLivePlotStandsRightOfThePicture) {
    const std::string drawn = plottedBy("plotBeside", counts + R"(
animate(moved, add, m => circle((0.5, 0.5), 0.1, ink), settings, until = m => m >= 2, time = m => m, plot = m => (m, 3 - m))
)");
    const std::vector<Row> before = {{0, 0, 960, 540, 0, 0, 0},
                                     {0, 30, 480, 510},
                                     {240, 270, 240, 270, 48, 255, 0, 0},
                                     {480, 0, 960, 540},
                                     {504, 24, 936, 24, 0.5, 204, 204, 204},
                                     {936, 24, 936, 516, 0.5, 204, 204, 204},
                                     {936, 516, 504, 516, 0.5, 204, 204, 204},
                                     {504, 516, 504, 24, 0.5, 204, 204, 204}};
    std::vector<Row> expected = before;
    expected.push_back(shown);
    expected.insert(expected.end(), before.begin(), before.end());
    expected.insert(expected.end(),
                    {{504, 24, 936, 516}, cleared, {504, 94.286, 590.4, 445.714, 1}, {90, 170, 240}, shown});
    expected.insert(expected.end(), before.begin(), before.end());
    expected.insert(expected.end(),
                    {{504, 24, 936, 516}, cleared, {504, 94.286, 676.8, 375.429, 1}, {90, 170, 240}, shown, {-1}});
    checkRows(rowsOf(drawn), expected);
}

// Worked out by a script: the plot's left, top, right and bottom edge.
TEST(aPlotsPortionAndAspectSayWhereItStands) {
    const std::string drawn = plottedBy("plotFrames", R"(
told(width: i64, height: i64, plot: PlotSettings) :=
    frame := plotFrame(AnimationSettings(x = 0 .. 1, y = 0 .. 1, width = width, height = height, plot = plot))
    print(frame.left, frame.top, frame.right, frame.bottom)
told(960, 540, PlotSettings())
told(960, 540, PlotSettings(aspect = 1.5))
told(960, 540, PlotSettings(portion = 0.6, aspect = 1.5))
told(960, 540, PlotSettings(aspect = 1))
told(960, 540, PlotSettings(aspect = 0.5))
told(960, 540, PlotSettings(portion = 0.75))
told(100, 50, PlotSettings())
)");
    checkRows(rowsOf(drawn), {{504, 24, 936, 516},
                              {504, 126, 936, 414},
                              {408, 94, 936, 446},
                              {504, 54, 936, 486},
                              {597, 24, 843, 516},
                              {264, 24, 936, 516},
                              {55, 5, 95, 45}});
}

TEST(aPictureGetsWhatThePlotsPortionLeaves) {
    const std::string start = R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(portion = 0.75))
moved := 0
add(mut m: i64) := m += 1
animate(moved, add, m => overlay([]), settings, until = m => true, time = m => m)";
    const std::vector<Row> beside = rowsOf(plottedBy("plotPortion", start + ", plot = m => (m, m))\n"));
    REQUIRE(beside.size() > 2);
    CHECK(isClose(beside[1], {0, 150, 240, 390}));
    CHECK(isClose(beside[2], {240, 0, 960, 540}));
    // With no `plot` its settings change nothing.
    const std::vector<Row> alone = rowsOf(drawnBy("plotNone", start + ")\n"));
    checkRows(alone, {{0, 0, 960, 540, 0, 0, 0},
                      {210, 0, 750, 540},
                      shown,
                      {0, 0, 960, 540, 0, 0, 0},
                      {210, 0, 750, 540},
                      shown,
                      {-1}});
}

TEST(plotSettingsNoPlotCanHaveStopTheProgram) {
    const std::pair<std::string, std::string> wrong[] = {
        {"portion = a", "0 < portion < 1"},
        {"portion = a - 1", "0 < portion < 1"},
        {"aspect = -a", "0 <= aspect < inf"},
        {"aspect = a * inf", "0 <= aspect < inf"},
        {"follow = a - 1", "follow > 0"},
        {"follow = a * nan", "follow > 0"},
        {"x = a .. 0", "x.start == inf or -inf < x.start < x.end < inf"},
        {"y = a .. 1", "y.start == inf or -inf < y.start < y.end < inf"},
        {"y = -inf .. a", "y.start == inf or -inf < y.start < y.end < inf"}};
    std::size_t number = 0;
    for (const auto& [settings, check] : wrong) {
        const ProgramRun run =
            animated("plotSettings" + std::to_string(number++),
                     "start(a: f64) := AnimationSettings(x = 0 .. 1, y = 0 .. 1, plot = " "PlotSettings(" + settings +
                         "))\nmade := start(1.0)\nanimate(made, s => print(1), s => overlay([]), " "made)\n");
        CHECK(run.errors.starts_with("error at run time: check failed: " + check + "\n"));
    }
}

// The point of the state before any step first, then one a step, 6 steps a picture; `until`'s last one too.
TEST(aLivePlotIsAskedForAPointAtEveryStep) {
    const ProgramRun run = animated("plotEveryStep", counting + R"(
point(c: Counter) :=
    print(100 + c.steps)
    return (c.steps, c.steps)
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 8, plot = point)
print(true, counter.steps)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "100\n0\n101\n102\n103\n104\n105\n106\n6\n107\n108\n8\ntrue 8\n");
}

// Worked out by a script, the axis after each value: a twentieth of it stays empty beyond the values, but not beyond
// zero; it goes to a round number, at least doubles, and never shrinks. One value alone stands in the middle, for as
// long as it is alone.
TEST(anAxisGrowsInJumpsToARoundNumber) {
    const std::string drawn = plottedBy("plotAxes", R"(
told(values: List[f64], least: f64 = 0) :=
    axis := Axis()
    for value in values do
        axis.reach(value)
        jumped := axis.grow(least)
        print(axis.low, axis.high, if jumped then 1 else 0)
told([0, 0.016, 1, 1.13, 1.15, 5, 9.6, 126])
told([1.2, 1.1, -1.19, 1.21, -30])
told([0, -1, -2, 1])
told([5, 5, 5.5])
told([1000, 1000.5, 999])
told([2 * 10^9, 7 * 10^9])
told([0, 1, 4.7, 4.8, 9.6], 5)
told([2000, 2001], 5)
told([0, 1, 2, -1, 9])
told([0, 1, -1], 5)
both := Axis()
for value in [1, 2] do both.reach(value)
both.grow(0)
for value in [0.5, 2.5] do both.reach(value)
both.grow(0)
print(both.low, both.high, 1)
)");
    checkRows(rowsOf(drawn), {{-1, 1, 1},
                              {0, 0.02, 1},
                              {0, 1.2, 1},
                              {0, 1.2, 0},
                              {0, 2.5, 1},
                              {0, 6, 1},
                              {0, 12, 1},
                              {0, 150, 1},
                              {0.6, 1.8, 1},
                              {1.08, 1.22, 1},
                              {-1.5, 1.5, 1},
                              {-1.5, 1.5, 0},
                              {-40, 10, 1},
                              {-1, 1, 1},
                              {-1.2, 0, 1},
                              {-2.5, 0, 1},
                              {-3, 3, 1},
                              {2.5, 7.5, 1},
                              {2.5, 7.5, 0},
                              {4.9, 5.6, 1},
                              {500, 1500, 1},
                              {999.9, 1000.6, 1},
                              {998.5, 1001, 1},
                              {1000000000, 3000000000, 1},
                              {1000000000, 8000000000, 1},
                              {-1, 1, 1},
                              {0, 5, 1},
                              {0, 5, 0},
                              {0, 10, 1},
                              {0, 20, 1},
                              {1000, 3000, 1},
                              {1999, 2005, 1},
                              {-1, 1, 1},
                              {0, 1.2, 1},
                              {0, 2.5, 1},
                              {-3, 3, 1},
                              {-4, 10, 1},
                              {-1, 1, 1},
                              {0, 5, 1},
                              {-6, 6, 1},
                              {0, 3, 1}});
}

// Four pictures a second, so the fifth is the first with a curve, all of it; an animation that ends sooner shows it at
// its end.
TEST(aLivePlotIsEmptyForItsFirstSecond) {
    const auto pictures = [](const std::string& name, int steps) {
        const std::string drawn =
            plottedBy(name, R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 4, speed = 4)
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= )" +
                                std::to_string(steps) + ", time = m => m, plot = m => (m, m % 2))\n");
        std::vector<std::size_t> pieces;
        std::size_t curves = 0;
        for (const Row& row : rowsOf(drawn)) {
            curves += row.size() == curveNumbers ? 1 : 0;
            if (row == Row{4}) {
                pieces.push_back(curves);
                curves = 0;
            }
        }
        return pieces;
    };
    CHECK((pictures("plotEmpty", 6) == std::vector<std::size_t>{0, 0, 0, 0, 4, 1, 1}));
    CHECK((pictures("plotEndsEarly", 2) == std::vector<std::size_t>{0, 0, 2}));
}

// Five seconds of watching, 50 of the clock's at ten times the speed; anything else across is fitted to what there is.
TEST(anAxisShowingTheTimeStartsFiveSecondsLong) {
    const auto firstEnd = [](const std::string& name, const std::string& plot) {
        const std::vector<PlotPicture> pictures = picturesOf(plottedBy(name, R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 10)
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 10, time = m => m, plot = )" +
                                                                                 plot + ")\n"));
        return pictures.back().pieces.back()[2];
    };
    CHECK(std::abs(firstEnd("plotTimeAcross", "m => (m, m % 2)") - (504 + 432 * 10.0 / 50)) < 0.01);
    CHECK(std::abs(firstEnd("plotTwiceTheTime", "m => (2 * m, m % 2)") - (504 + 432 * 20.0 / 25)) < 0.01);
}

// Two steps wide and one high, from the first picture on, which nothing has to be guessed for; then they never move.
TEST(aPlotsBoundsHoldFromTheFirstPicture) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotBounds", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(x = 2 .. 4, y = 0 .. 1))
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 30, time = m => m, plot = m => (m, m % 2))
)"));
    REQUIRE_EQUAL(pictures.size(), 31u);
    for (std::size_t steps = 0; steps < pictures.size(); ++steps) {
        CHECK_EQUAL(pictures[steps].isCleared, steps == 0);
        REQUIRE_EQUAL(pictures[steps].pieces.size(), 1u);
        const Row& piece = pictures[steps].pieces.front();
        const double from = static_cast<double>(steps == 0 ? 0 : steps - 1);
        const double to = static_cast<double>(steps);
        CHECK(isClose(piece, {504 + (from - 2) * 216, std::fmod(from, 2) == 0 ? 516.0 : 24.0, 504 + (to - 2) * 216,
                              steps % 2 == 0 ? 516.0 : 24.0, 1}));
    }
}

// Four pictures a second; the time's axis starts five seconds long, 20 of the clock's, so only the first picture, which
// can't tell the time yet, is empty.
TEST(withOnlyItsHeightSetAPlotAgainstTheTimeStartsAtOnce) {
    const std::vector<Row> rows = rowsOf(plottedBy("plotOnlyUp", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 4, speed = 4, plot = PlotSettings(y = 0 .. 2))
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 6, time = m => m, plot = m => (m, m % 2))
)"));
    std::vector<Row> pieces;
    std::ranges::copy_if(rows, std::back_inserter(pieces), [](const Row& row) { return row.size() == curveNumbers; });
    REQUIRE_EQUAL(pieces.size(), 6u);
    CHECK(isClose(pieces[0], {504, 516, 525.6, 270, 1}));
    CHECK(isClose(pieces[5], {612, 270, 633.6, 516, 1}));
}

// A feature a hundredth high among values of 1,000: upwards the axis fits what lies between 10 and 12 alone, and the
// empty second starts when the curve comes there.
TEST(withOnlyItsWidthSetAPlotFitsWhatIsSeenThere) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotOnlyAcross", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(x = 10 .. 12))
moved := 0
feature(m: i64) :=
    heights := [0.1, 0.115, 0.12]
    return (m, if 10 <= m <= 12 then heights[m - 10] else 1000.0)
animate(moved, add, m => overlay([]), settings, until = m => m >= 14, time = m => m, plot = feature)
)"));
    REQUIRE_EQUAL(pictures.size(), 15u);
    for (std::size_t steps = 0; steps < 11; ++steps) {
        CHECK(pictures[steps].pieces.empty());
    }
    // The last jump is at 12, when all the feature is there; from 10 to 11 to 12 it climbs through the plot.
    CHECK(pictures[12].isCleared && !pictures[13].isCleared && !pictures[14].isCleared);
    std::vector<double> heights;
    for (const Row& piece : pictures[12].pieces) {
        if (piece[2] > 503 && piece[2] < 937) {
            heights.push_back(piece[3]);
        }
    }
    REQUIRE_EQUAL(heights.size(), 3u);
    CHECK(heights[0] < 516 && heights[0] - heights[1] > 100 && heights[1] - heights[2] > 30 && heights[2] > 24);
}

// From the third step on the curve is above the set height: an axis showing the time goes on, 5, 10 and 20 long, and
// any other fits the thousandths seen before, not the 50 after.
TEST(whatLeavesTheHeightSetMovesOnlyAnAxisShowingTheTime) {
    const auto plotted = [](const std::string& name, const std::string& across) {
        return picturesOf(plottedBy(name, R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(y = 0 .. 1))
moved := 0
leaving(m: i64) := ()" + across + R"(, if m < 3 then 0.5 else 9.0)
animate(moved, add, m => overlay([]), settings, until = m => m >= 12, time = m => m, plot = leaving)
)"));
    };
    std::vector<std::size_t> jumps;
    const std::vector<PlotPicture> time = plotted("plotLeavingTime", "m");
    for (std::size_t steps = 0; steps < time.size(); ++steps) {
        if (time[steps].isCleared) {
            jumps.push_back(steps);
        }
    }
    CHECK((jumps == std::vector<std::size_t>{1, 5, 10}));
    std::vector<Row> newest;
    for (const PlotPicture& picture : plotted("plotLeavingOther", "if m < 3 then m / 1000 else 50.0")) {
        newest = picture.isCleared ? picture.pieces : newest;
    }
    REQUIRE(!newest.empty());
    CHECK(newest.front()[2] > 700 && newest.front()[2] < 936 && std::abs(newest.front()[3] - 270) < 0.01);
}

// Both start at 0, but the second point tells them apart: the axis fits a thousandth, not five seconds.
TEST(anAxisThatStartsAsTheTimeDoesIsNotTakenForIt) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotChance", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(y = 0 .. 1))
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 1, time = m => m, plot = m => (m / 1000, 0.5))
)"));
    REQUIRE_EQUAL(pictures.size(), 2u);
    CHECK(pictures[0].pieces.empty());
    REQUIRE_EQUAL(pictures[1].pieces.size(), 1u);
    CHECK(isClose(pictures[1].pieces.front(), {504, 270, 864, 270, 1}));
}

// So far outside the bounds that its place has more digits than there are; the line there still goes straight up.
TEST(aValueFarOutsideTheBoundsIsStillDrawnTowards) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotFarOutside", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 3, plot = PlotSettings(x = 0 .. 4, y = 0 .. 0.000000001))
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 3, time = m => m, plot = m => (m, if m == 1 then 1e299 else 0.0))
)"));
    REQUIRE_EQUAL(pictures.size(), 2u);
    const std::vector<Row>& pieces = pictures.back().pieces;
    REQUIRE_EQUAL(pieces.size(), 3u);
    CHECK(isClose({pieces[0][0], pieces[0][1], pieces[0][2]}, {504, 516, 612}) && pieces[0][3] < -1e14 &&
          pieces[0][3] > -1e16);
    CHECK(isClose({pieces[1][2], pieces[1][3], pieces[2][2], pieces[2][3]}, {720, 516, 828, 516}));
}

// The newest 8 of the time, with a tenth of room ahead: it stands still until 8 have passed, then slides. The oldest
// quarter fades, by how old each piece's newer end is.
TEST(aFollowingPlotSlidesWithTheTime) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotFollow", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(y = 0 .. 1, follow = 8))
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 30, time = m => m, plot = m => (m, m % 2))
)"));
    REQUIRE_EQUAL(pictures.size(), 31u);
    for (int now = 1; now <= 30; ++now) {
        const int first = std::max(0, now - 8);
        const auto across = [first](int time) { return 504 + (time - first) * 432 / 8.8; };
        const auto down = [](int time) { return time % 2 == 0 ? 516.0 : 24.0; };
        std::vector<Row> expected;
        for (int from = first; from < now; ++from) {
            expected.push_back({across(from), down(from), across(from + 1), down(from + 1), 1});
            const double strength = (from + 1 - (now - 8)) / 2.0;
            if (strength < 1) {
                expected.back().push_back(strength);
            }
        }
        CHECK(pictures[now].isCleared);
        checkRows(pictures[now].pieces, expected);
    }
}

// Not of watching: ten of the clock's pass each second.
TEST(aPlotFollowsTheSimulationsOwnTime) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotFollowSpeed", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 10, plot = PlotSettings(follow = 20))
moved := 100
animate(moved, add, m => overlay([]), settings, until = m => m >= 150, time = m => m, plot = m => (m, m % 2))
)"));
    REQUIRE_EQUAL(pictures.size(), 6u);
    // From where the clock stood at the start, 100, to 110; then from 130 to 150.
    CHECK_EQUAL(pictures[1].pieces.size(), 10u);
    CHECK(std::abs(pictures[1].pieces.front()[0] - 504) < 0.01);
    CHECK(std::abs(pictures[1].pieces.back()[2] - (504 + 432 * 10.0 / 22)) < 0.01);
    CHECK_EQUAL(pictures[5].pieces.size(), 20u);
    CHECK(std::abs(pictures[5].pieces.front()[0] - 504) < 0.01);
    CHECK(std::abs(pictures[5].pieces.back()[2] - (504 + 432 * 20.0 / 22)) < 0.01);
}

TEST(withoutAClockAPlotFollowsSixtyStepsASecond) {
    const std::string drawn = plottedBy("plotFollowNoClock", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1)
moved := 0
run := Run(0)
live := LivePlot(true, [], false, Axis(), Axis(), follow = 1)
catchUp(moved, run, live, add, m => false, m => 0, m => (m, m), false, 3, settings)
print(live.times.len(), live.times[59], live.times[179])
)");
    checkRows(rowsOf(drawn), {{180, 1, 3}});
}

// Half of each round of a circle, on axes that stand still. Every point of it lies on a piece as strong as its age
// says, and nothing is left where it was before.
TEST(aFollowingPhasePortraitIsATrail) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotTrail", R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1100, plot = PlotSettings(follow = 500))
moved := 0
add(mut m: i64) := m += 1
turn(m: i64) := (cos(2 * pi * m / 1000), sin(2 * pi * m / 1000))
animate(moved, add, m => overlay([]), settings, until = m => m >= 11000, time = m => m, plot = turn)
)"));
    REQUIRE_EQUAL(pictures.size(), 11u);
    for (int number = 2; number <= 10; ++number) {
        const std::vector<Row>& pieces = pictures[number].pieces;
        const int now = 1100 * number;
        CHECK(pieces.size() > 50 && pieces.size() < 300);
        // The nearest piece to a point of the run, how far from it, and how strong it is.
        const auto nearest = [&pieces](int time) {
            const double angle = 2 * 3.14159265358979323846 * time / 1000;
            std::pair<double, double> best = {1000, 0};
            for (const Row& piece : pieces) {
                // Both axes from -1.5 to 1.5, the plot 432 by 492 pixels.
                const double away =
                    distanceTo(piece, 504 + (std::cos(angle) + 1.5) * 144, 516 - (std::sin(angle) + 1.5) * 164);
                best = std::min(best, {away, piece.size() == curveNumbers ? 1 : piece.back()});
            }
            return best;
        };
        for (int age = 0; age < 500; age += 3) {
            const auto [away, strength] = nearest(now - age);
            CHECK(away < 0.06);
            CHECK(std::abs(strength - std::min(1.0, (500 - age) / 125.0)) < 0.07);
        }
        CHECK(nearest(now - 750).first > 100);
        CHECK_EQUAL(pieces.back().size(), curveNumbers);
    }
}

// What stands in the bounds of the newest 10 is seen, and nothing once those have left them.
TEST(aFollowingPlotsBoundsHold) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotFollowBounds", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(x = 0 .. 20, y = 0 .. 1, follow = 10))
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 40, time = m => m, plot = m => (m, m % 2))
)"));
    REQUIRE_EQUAL(pictures.size(), 41u);
    CHECK_EQUAL(pictures[15].pieces.size(), 10u);
    CHECK(std::abs(pictures[15].pieces.front()[0] - (504 + 432 * 5.0 / 20)) < 0.01);
    CHECK(std::abs(pictures[15].pieces.back()[2] - (504 + 432 * 15.0 / 20)) < 0.01);
    for (const Row& piece : pictures[31].pieces) {
        CHECK(piece[0] > 936 && piece[2] > 936);
    }
}

// The point at 4 stands alone between two gaps: a dot, 1 of the 2 from gone that the fading takes.
TEST(aFollowingPlotKeepsItsGaps) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotFollowGaps", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(y = 0 .. 1, follow = 8))
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 11, time = m => m, plot = m => (m, if m == 3 or m == 5 then nan else (m % 2)))
)"));
    REQUIRE_EQUAL(pictures.size(), 12u);
    const std::vector<Row>& pieces = pictures.back().pieces;
    REQUIRE_EQUAL(pieces.size(), 6u);
    CHECK(isClose(pieces[0], {504 + 432 / 8.8, 516, 504 + 432 / 8.8, 516, 1, 0.5}));
    CHECK(isClose(pieces[1], {504 + 3 * 432 / 8.8, 516, 504 + 4 * 432 / 8.8, 24, 1}));
}

// The newest piece is seen whole, however short the time shown.
TEST(aPlotFollowingLessThanAStepShowsTheNewestPiece) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotFollowLittle", R"(
add(mut m: i64) := m += 1
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, plot = PlotSettings(x = 0 .. 2, y = 0 .. 2, follow = 0.25))
moved := 0
animate(moved, add, m => overlay([]), settings, until = m => m >= 9, time = m => m, plot = m => (m % 2, m % 3))
)"));
    REQUIRE_EQUAL(pictures.size(), 10u);
    for (std::size_t steps = 1; steps < pictures.size(); ++steps) {
        REQUIRE_EQUAL(pictures[steps].pieces.size(), 1u);
        CHECK_EQUAL(pictures[steps].pieces.front().size(), curveNumbers);
    }
}

// Up and down at every step, so no two pieces are one line.
TEST(onlyWhatIsNewIsAddedUntilAnAxisJumps) {
    const std::string zigzag = counts + R"(
animate(moved, add, m => overlay([]), settings, until = m => m >= 60, time = m => m, plot = m => (m, m % 2))
)";
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotOnlyNew", zigzag));
    REQUIRE_EQUAL(pictures.size(), 61u);
    std::size_t jumps = 0;
    for (std::size_t steps = 1; steps < pictures.size(); ++steps) {
        CHECK_EQUAL(pictures[steps].pieces.size(), pictures[steps].isCleared ? steps : 1);
        jumps += pictures[steps].isCleared ? 1 : 0;
        if (!pictures[steps].isCleared) {
            // It goes on from where the picture before ended.
            CHECK_EQUAL(pictures[steps].pieces.front()[0], pictures[steps - 1].pieces.back()[2]);
            CHECK_EQUAL(pictures[steps].pieces.front()[1], pictures[steps - 1].pieces.back()[3]);
        }
    }
    // Both axes at once, the time's 5 seconds long; then it is 10, 20, 40 and 80.
    CHECK_EQUAL(jumps, 5u);
}

// As after a move to a screen of another scale.
TEST(aCurveTheWindowLostIsDrawnAnew) {
    const std::string has = "toldHasCurve(number: i64) := true";
    std::string functions = toldFunctions;
    functions.replace(functions.find(has), has.size(), "toldHasCurve(number: i64) := false");
    const std::string drawn = plottedBy("plotLost", counts + R"(
animate(moved, add, m => overlay([]), settings, until = m => m >= 20, time = m => m, plot = m => (m, m % 2))
)",
                                        functions);
    const std::vector<PlotPicture> pictures = picturesOf(drawn);
    REQUIRE_EQUAL(pictures.size(), 21u);
    for (std::size_t steps = 1; steps < pictures.size(); ++steps) {
        CHECK(pictures[steps].isCleared);
        CHECK_EQUAL(pictures[steps].pieces.size(), steps);
    }
}

// Twice round a figure eight in one picture, as it bends both ways: few pieces, each going on from the one before, and
// every point within a quarter of a pixel of one.
TEST(aLongCurveIsThinnedNoFurtherThanAQuarterOfAPixel) {
    const int count = 10000;
    const std::string drawn = plottedBy("plotThinned", R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 20000)
moved := 0
add(mut m: i64) := m += 1
turn(m: i64) := (cos(4 * pi * m / 10000), sin(8 * pi * m / 10000))
animate(moved, add, m => overlay([]), settings, until = m => m >= 10000, time = m => m, plot = turn)
)");
    const std::vector<PlotPicture> pictures = picturesOf(drawn);
    REQUIRE_EQUAL(pictures.size(), 2u);
    const std::vector<Row>& pieces = pictures.back().pieces;
    CHECK(pieces.size() > 50 && pieces.size() < 400);
    double furthest = 0;
    for (int index = 0; index <= count; ++index) {
        const double angle = 4 * 3.14159265358979323846 * index / count;
        // Both axes from -1.5 to 1.5, the plot 432 by 492 pixels.
        const double x = 504 + (std::cos(angle) + 1.5) * 144;
        const double y = 516 - (std::sin(2 * angle) + 1.5) * 164;
        double nearest = 1000;
        for (const Row& piece : pieces) {
            nearest = std::min(nearest, distanceTo(piece, x, y));
        }
        furthest = std::max(furthest, nearest);
    }
    CHECK(furthest < 0.26);
    for (std::size_t index = 1; index < pieces.size(); ++index) {
        CHECK_EQUAL(pieces[index][0], pieces[index - 1][2]);
        CHECK_EQUAL(pieces[index][1], pieces[index - 1][3]);
    }
}

// Straight on and back again in one picture: the turning point is kept.
TEST(aStraightCurveIsOnePieceEachWay) {
    const std::string drawn = plottedBy("plotStraight", R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 2000)
moved := 0
add(mut m: i64) := m += 1
there(m: i64) := if m <= 700 then (m, m) else (1400 - m, 1400 - m)
animate(moved, add, m => overlay([]), settings, until = m => m >= 1000, time = m => m, plot = there)
)");
    const std::vector<PlotPicture> pictures = picturesOf(drawn);
    REQUIRE_EQUAL(pictures.size(), 2u);
    CHECK_EQUAL(pictures.back().pieces.size(), 2u);
}

// A value that is no number, or endless, leaves a gap; a point alone between two is a dot.
TEST(aValueThatIsNoNumberLeavesAGapInTheCurve) {
    const std::string start = R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 6)
moved := 0
add(mut m: i64) := m += 1
)";
    const std::string drawn = plottedBy("plotGaps", start + R"(
holed(m: i64) -> (x: f64, y: f64) :=
    if m == 2 then return (m, nan)
    if m == 4 then return (inf, 1)
    return (m, m % 2)
animate(moved, add, m => overlay([]), settings, until = m => m >= 6, time = m => m, plot = holed)
)");
    const std::vector<PlotPicture> pictures = picturesOf(drawn);
    REQUIRE_EQUAL(pictures.size(), 2u);
    // Across from 0 to 7, up from 0 to 1.2: 61.714 pixels a step and 410 up.
    checkRows(pictures.back().pieces,
              {{504, 516, 565.714, 106, 1}, {689.143, 106, 689.143, 106, 1}, {812.571, 106, 874.286, 516, 1}});
    const std::string none = plottedBy("plotNoNumbers", start + R"(
animate(moved, add, m => overlay([]), settings, until = m => m >= 6, time = m => m, plot = m => (m, nan))
)");
    for (const PlotPicture& picture : picturesOf(none)) {
        CHECK(picture.pieces.empty());
    }
}

// As an energy kept to its last digits: rounding is not blown up to fill the plot, nor is all drawn anew for it.
TEST(aValueThatStandsStillIsAFlatLineInTheMiddle) {
    const std::vector<PlotPicture> pictures = picturesOf(plottedBy("plotFlat", counts + R"(
animate(moved, add, m => overlay([]), settings, until = m => m >= 60, time = m => m, plot = m => (m, 5 + m * 1e-14))
)"));
    REQUIRE_EQUAL(pictures.size(), 61u);
    std::size_t jumps = 0;
    for (std::size_t index = 1; index < pictures.size(); ++index) {
        jumps += pictures[index].isCleared ? 1 : 0;
        REQUIRE_EQUAL(pictures[index].pieces.size(), 1u);
        const Row& piece = pictures[index].pieces.front();
        CHECK(std::abs(piece[1] - 270) < 0.01 && std::abs(piece[3] - 270) < 0.01);
    }
    CHECK_EQUAL(jumps, 5u);
}

// Its frame and its line at zero are the background's own colour drawn towards black; `color` is for shapes alone.
TEST(onALightBackgroundThePlotsFrameIsDark) {
    const std::vector<Row> rows = rowsOf(plottedBy("plotLight", R"(
settings := AnimationSettings(x = 0 .. 1, y = 0 .. 1, framesPerSecond = 1, speed = 1, background = (255, 255, 255), color = (255, 0, 0))
moved := 0
add(mut m: i64) := m += 1
animate(moved, add, m => overlay([]), settings, until = m => true, time = m => m, plot = m => (m, 2 * m - 1))
)"));
    std::vector<Row> strokes;
    std::ranges::copy_if(rows, std::back_inserter(strokes), [](const Row& row) { return row.size() == strokeNumbers; });
    // Four for the first picture's frame, four for the second's, and its line at zero.
    REQUIRE_EQUAL(strokes.size(), 9u);
    for (std::size_t index = 0; index < 8; ++index) {
        CHECK((Row(strokes[index].begin() + 5, strokes[index].end()) == Row{51, 51, 51}));
    }
    CHECK((Row(strokes[8].begin() + 5, strokes[8].end()) == Row{191, 191, 191}));
}

// Through the runtime's own window, moving the state as with no plot.
TEST(anAnimationWithAPlotMovesAsWithoutOne) {
    const ProgramRun run = animated("plotRuntime", R"(Pendulum := struct
    angle: f64
    speed: f64 = 0.0
    time: f64 = 0.0
    step(mut self, dt: f64) :=
        self.speed -= 9.81 * sin(self.angle) * dt
        self.angle += self.speed * dt
        self.time += dt
settings := AnimationSettings(x = -1.2 .. 1.2, y = -1.2 .. 0.2, framesPerSecond = 1000, speed = 100, plot = PlotSettings(aspect = 1))
swing(p: Pendulum) := circle((sin(p.angle), -cos(p.angle)), 0.08)
plain := Pendulum(1.2)
plotted := Pendulum(1.2)
animate(plain, p => p.step(0.001), swing, settings, until = p => p.time >= 5, time = p => p.time)
animate(plotted, p => p.step(0.001), swing, settings, until = p => p.time >= 5, time = p => p.time, plot = p => (p.angle, p.speed))
print(plain.angle == plotted.angle, plain.time == plotted.time)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "true true\n");
}

TEST(aProgramsOwnPlotSettingsIsNotTheAnimations) {
    const ProgramRun run = animated("plotOwnSettings", counting + R"(
PlotSettings := struct
    lines: i64
Axis := 4
animate(counter, stepCounter, drawCounter, settings, until = c => c.steps >= 1, plot = c => (c.steps, 1))
print(PlotSettings(3).lines, Axis)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "0\n1\n3 4\n");
}
