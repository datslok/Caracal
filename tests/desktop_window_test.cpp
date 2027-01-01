#include "test.h"

#include "build_helpers.h"
#include "runtime/car_files.h"
#include "runtime/desktop_window.h"
#include "runtime/picture.h"
#include "told_window.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

// A window to draw in (docs/architecture/desktop-window.md), never shown: what is drawn is read from its picture in
// memory, and keys are posted to it.

namespace {

constexpr std::uint32_t red = 0xFF0000;
constexpr std::uint32_t black = 0;

// The rows of a picture as text, `#` for a dot of the colour.
std::vector<std::string> rowsOf(const runtime::Picture& picture, std::uint32_t color) {
    std::vector<std::string> rows;
    for (int row = 0; row < picture.height; ++row) {
        std::string text;
        for (int column = 0; column < picture.width; ++column) {
            text += picture.dots[row * picture.width + column] == color ? '#' : '.';
        }
        rows.push_back(text);
    }
    return rows;
}

std::vector<std::string> rowsAfterFilling(const runtime::Box& box, double scale = 1.0) {
    std::vector<std::uint32_t> dots(6 * 4, black);
    const runtime::Picture picture = {.dots = dots.data(), .width = 6, .height = 4};
    runtime::fillBox(picture, box, scale, red);
    return rowsOf(picture, red);
}

// How red each dot is, 00 to FF, row by row.
std::vector<std::string> redsOf(const runtime::Picture& picture) {
    std::vector<std::string> rows;
    for (int row = 0; row < picture.height; ++row) {
        std::string text;
        for (int column = 0; column < picture.width; ++column) {
            text += std::format("{:02X} ", picture.dots[row * picture.width + column] >> 16);
        }
        rows.push_back(text);
    }
    return rows;
}

// Of a 6 by 4 picture.
std::vector<std::string> redsAfterStroke(const runtime::Stroke& stroke) {
    std::vector<std::uint32_t> dots(6 * 4, black);
    const runtime::Picture picture = {.dots = dots.data(), .width = 6, .height = 4};
    runtime::drawStroke(picture, stroke, 1.0, red);
    return redsOf(picture);
}

// How much of a dot a stroke covers, straight from its distance: the rule in docs/architecture/desktop-window.md, with
// none of the runtime's shortcuts.
double coveredBy(const runtime::Stroke& stroke, double scale, double x, double y) {
    const double startX = stroke.startX * scale;
    const double startY = stroke.startY * scale;
    const double alongX = stroke.endX * scale - startX;
    const double alongY = stroke.endY * scale - startY;
    const double radius = stroke.radius * scale;
    const double squared = alongX * alongX + alongY * alongY;
    const double part =
        squared == 0 ? 0 : std::clamp(((x - startX) * alongX + (y - startY) * alongY) / squared, 0.0, 1.0);
    const double distance = std::hypot(x - startX - part * alongX, y - startY - part * alongY);
    return std::clamp(std::min(radius + 0.5 - distance, 2 * radius), 0.0, 1.0);
}

// The first dot whose red is more than one step from the rule's, told in words; empty when none is.
std::string firstWrongDot(const runtime::Stroke& stroke, double scale) {
    constexpr int width = 40;
    constexpr int height = 30;
    std::vector<std::uint32_t> dots(width * height, black);
    runtime::drawStroke({.dots = dots.data(), .width = width, .height = height}, stroke, scale, red);
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            const double wanted = 255 * coveredBy(stroke, scale, column + 0.5, row + 0.5);
            const int drawn = static_cast<int>(dots[row * width + column] >> 16);
            if (std::abs(drawn - wanted) > 1) {
                return std::format("({}, {}) to ({}, {}), radius {}, scale {}: dot {}, {} is {}, not {}", stroke.startX,
                                   stroke.startY, stroke.endX, stroke.endY, stroke.radius, scale, column, row, drawn,
                                   wanted);
            }
        }
    }
    return "";
}

// Windows' own functions, as a program's import table gives them, in the order the runtime names them.
runtime::DesktopCalls windowsCalls() {
    runtime::DesktopCalls calls;
    auto* addresses = reinterpret_cast<FARPROC*>(&calls);
    for (std::size_t index = 0; index < std::size(runtime::desktopCallNames); ++index) {
        const runtime::DesktopCallName& name = runtime::desktopCallNames[index];
        addresses[index] = GetProcAddress(LoadLibraryA(name.library), name.function);
        REQUIRE(addresses[index] != nullptr);
    }
    return calls;
}

// A window of the test's own, never shown, closed at its end.
class HiddenWindow {
public:
    HiddenWindow(long long width, long long height, int mostFrames = 0)
        : calls(windowsCalls()), number(runtime::caracalWindowOpen(&calls, 0, mostFrames, width, height)) {}
    HiddenWindow(const HiddenWindow&) = delete;
    HiddenWindow& operator=(const HiddenWindow&) = delete;
    ~HiddenWindow() {
        SendMessageW(handle(), WM_CLOSE, 0, 0);
    }

    HWND handle() const {
        return static_cast<HWND>(runtime::desktopWindow(number)->handle);
    }

    void show() const {
        runtime::caracalWindowShow(number, 0);
    }

    // A key pressed, or held on when it was down already.
    void postKey(int key, bool wasDown = false) const {
        PostMessageW(handle(), WM_KEYDOWN, static_cast<WPARAM>(key), wasDown ? 1 | (1 << 30) : 1);
    }

    bool pressed(int key) const {
        return runtime::caracalWindowPressed(number, key) != 0;
    }

private:
    runtime::DesktopCalls calls;

public:
    const long long number;
};

pipeline::Settings hidden() {
    pipeline::Settings settings;
    settings.lower.showWindows = false;
    return settings;
}

// What a program's shapes ask the runtime to draw: a square printed as left, top, right and bottom, a line or a circle
// as its two ends and its radius, each with its colour. It is window.car itself, as the program's own struct, over
// functions of these lines in place of the runtime's.
std::string filledBy(const std::string& testName, const std::string& drawing) {
    const std::span<const unsigned char> file = runtime::windowCar();
    const std::string window = toldText(std::string(file.begin(), file.end()));
    const ProgramRun run = buildAndRun(testName, toldFunctions + window + "\n" + drawing);
    CHECK_EQUAL(run.errors, "");
    return run.output;
}

} // namespace

TEST(aBoxFillsTheDotsInsideIt) {
    CHECK_EQUAL(rowsAfterFilling({.left = 1, .top = 2, .right = 4, .bottom = 3}),
                (std::vector<std::string>{"......", "......", ".###..", "......"}));
}

TEST(aBoxPartlyOutsideThePictureIsCutOff) {
    CHECK_EQUAL(rowsAfterFilling({.left = -1, .top = -5, .right = 2, .bottom = 2}),
                (std::vector<std::string>{"##....", "##....", "......", "......"}));
    CHECK_EQUAL(rowsAfterFilling({.left = 4, .top = 3, .right = 1e300, .bottom = 1e300}),
                (std::vector<std::string>{"......", "......", "......", "....##"}));
}

TEST(aBoxOfNoSizeOrNoPlaceFillsNothing) {
    const std::vector<std::string> nothing(4, "......");
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK_EQUAL(rowsAfterFilling({.left = 1, .top = 1, .right = 1, .bottom = 3}), nothing);
    CHECK_EQUAL(rowsAfterFilling({.left = 3, .top = 1, .right = 1, .bottom = 3}), nothing);
    CHECK_EQUAL(rowsAfterFilling({.left = nan, .top = 1, .right = 3, .bottom = 3}), nothing);
    CHECK_EQUAL(rowsAfterFilling({.left = 1, .top = 1, .right = 3, .bottom = nan}), nothing);
}

// Neighbours still meet with no gap and no overlap on a screen at 150%: each edge is rounded.
TEST(boxesSideBySideMeetOnAScaledScreen) {
    CHECK_EQUAL(rowsAfterFilling({.left = 0, .top = 0, .right = 1, .bottom = 1}, 1.5),
                (std::vector<std::string>{"##....", "##....", "......", "......"}));
    CHECK_EQUAL(rowsAfterFilling({.left = 1, .top = 0, .right = 2, .bottom = 1}, 1.5),
                (std::vector<std::string>{"..#...", "..#...", "......", "......"}));
}

// One dot thick, through the middles of a row's dots: that row and no other.
TEST(aStrokeAlongARowOfDotsIsSharp) {
    CHECK_EQUAL(redsAfterStroke({.startX = 1.5, .startY = 1.5, .endX = 3.5, .endY = 1.5, .radius = 0.5}),
                (std::vector<std::string>{"00 00 00 00 00 00 ", "00 FF FF FF 00 00 ", "00 00 00 00 00 00 ",
                                          "00 00 00 00 00 00 "}));
}

TEST(aStrokeBetweenTwoRowsOfDotsIsSharedByThem) {
    CHECK_EQUAL(redsAfterStroke({.startX = 1.5, .startY = 2, .endX = 3.5, .endY = 2, .radius = 0.5}),
                (std::vector<std::string>{"00 00 00 00 00 00 ", "00 80 80 80 00 00 ", "00 80 80 80 00 00 ",
                                          "00 00 00 00 00 00 "}));
}

// Half a dot thick, it is half as strong, so a line growing thinner fades and doesn't break up.
TEST(aStrokeThinnerThanADotIsFainter) {
    CHECK_EQUAL(redsAfterStroke({.startX = 1.5, .startY = 1.5, .endX = 3.5, .endY = 1.5, .radius = 0.25}),
                (std::vector<std::string>{"00 00 00 00 00 00 ", "00 80 80 80 00 00 ", "00 00 00 00 00 00 ",
                                          "00 00 00 00 00 00 "}));
}

TEST(theEdgeOfAStrokeMixesWithWhatIsUnderIt) {
    std::vector<std::uint32_t> dots = {0x00FF40, 0x00FF40};
    runtime::drawStroke({.dots = dots.data(), .width = 1, .height = 2},
                        {.startX = 0.5, .startY = 0, .endX = 0.5, .endY = 0, .radius = 1}, 1.0, red);
    CHECK_EQUAL(dots[0], red);
    CHECK_EQUAL(dots[1], 0x00FF40u);
    runtime::drawStroke({.dots = dots.data(), .width = 1, .height = 2},
                        {.startX = -5, .startY = 1, .endX = 5, .endY = 1, .radius = 0.5}, 1.0, 0x0000FF);
    CHECK_EQUAL(dots[0], 0x800080u);
    CHECK_EQUAL(dots[1], 0x0080A0u);
}

// Lines of every slope, thickness and length, circles, on screens of several scales, many partly outside.
TEST(everyDotOfAStrokeIsAsItsDistanceSays) {
    std::mt19937 random(20261230);
    const auto between = [&random](double low, double high) { return low + (high - low) * (random() / 4294967296.0); };
    for (int round = 0; round < 3000; ++round) {
        runtime::Stroke stroke = {.startX = between(-10, 50),
                                  .startY = between(-10, 40),
                                  .endX = between(-10, 50),
                                  .endY = between(-10, 40),
                                  .radius = between(0, round % 2 == 0 ? 2 : 15)};
        if (round % 5 == 0) {
            stroke.endX = stroke.startX;
        }
        if (round % 7 == 0) {
            stroke.endY = stroke.startY;
        }
        const std::string wrong = firstWrongDot(stroke, round % 3 == 0 ? 1.5 : 1.0);
        CHECK_EQUAL(wrong, "");
        if (!wrong.empty()) {
            return;
        }
    }
}

// On whole and half places, where rounding an edge goes either way.
TEST(everyDotOfAStrokeOnTheGridIsAsItsDistanceSays) {
    for (int place = 0; place < 4 * 4 * 4 * 4; ++place) {
        const runtime::Stroke stroke = {.startX = 10 + place % 4 * 0.5,
                                        .startY = 10 + place / 4 % 4 * 0.5,
                                        .endX = 20 + place / 16 % 4 * 0.5,
                                        .endY = 10 + place / 64 * 2.5,
                                        .radius = 0.5 + place % 5 * 0.5};
        CHECK_EQUAL(firstWrongDot(stroke, 1.0), "");
    }
}

TEST(aStrokeOfNoSizeOrNoPlaceDrawsNothing) {
    const std::vector<std::string> nothing(4, "00 00 00 00 00 00 ");
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinite = std::numeric_limits<double>::infinity();
    for (const double radius : {0.0, -1.0, nan, infinite}) {
        CHECK_EQUAL(redsAfterStroke({.startX = 1, .startY = 1, .endX = 4, .endY = 2, .radius = radius}), nothing);
    }
    for (const double place : {nan, infinite, -infinite}) {
        CHECK_EQUAL(redsAfterStroke({.startX = place, .startY = 1, .endX = 4, .endY = 2, .radius = 1}), nothing);
        CHECK_EQUAL(redsAfterStroke({.startX = 1, .startY = 1, .endX = 4, .endY = place, .radius = 1}), nothing);
        CHECK_EQUAL(redsAfterStroke({.startX = place, .startY = 1, .endX = place, .endY = 1, .radius = 1}), nothing);
        CHECK_EQUAL(redsAfterStroke({.startX = 1, .startY = 1, .endX = place, .endY = 1, .radius = 1}), nothing);
        CHECK_EQUAL(redsAfterStroke({.startX = 1, .startY = place, .endX = 1, .endY = 1, .radius = 1}), nothing);
    }
}

TEST(aStrokeReachingFarOutsideThePictureIsCutOff) {
    CHECK_EQUAL(redsAfterStroke({.startX = 3, .startY = -1e300, .endX = 3, .endY = 1e300, .radius = 1}),
                (std::vector<std::string>(4, "00 00 FF FF 00 00 ")));
    CHECK_EQUAL(redsAfterStroke({.startX = 3, .startY = 2, .endX = 3, .endY = 2, .radius = 1e300}),
                (std::vector<std::string>(4, "FF FF FF FF FF FF ")));
    CHECK_EQUAL(redsAfterStroke({.startX = 1e300, .startY = 2, .endX = 1e300, .endY = 2, .radius = 1}),
                (std::vector<std::string>(4, "00 00 00 00 00 00 ")));
}

TEST(eachPartOfAColorIsKeptInItsRange) {
    CHECK_EQUAL(runtime::colorOf(40, 200, 80), 0x28C850u);
    CHECK_EQUAL(runtime::colorOf(-1, 300, 255), 0x00FFFFu);
}

TEST(aWindowShowsWhatWasDrawnAndStartsTheNextFrameBlack) {
    const HiddenWindow window(100, 80);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    const int middle = inside.shown.width * (inside.shown.height / 2) + inside.shown.width / 2;
    runtime::caracalWindowFill(window.number, 0, 0, 100, 80, 255, 0, 0);
    CHECK_EQUAL(inside.shown.dots[middle], black);
    window.show();
    CHECK_EQUAL(inside.shown.dots[middle], red);
    CHECK_EQUAL(inside.drawn.dots[middle], black);
    window.show();
    CHECK_EQUAL(inside.shown.dots[middle], black);
    CHECK(!IsWindowVisible(window.handle()));
}

TEST(theInsideOfAWindowIsAsLargeAsItsPicture) {
    const HiddenWindow window(300, 200);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    RECT client;
    GetClientRect(window.handle(), &client);
    CHECK_EQUAL(client.right, static_cast<LONG>(inside.shown.width));
    CHECK_EQUAL(client.bottom, static_cast<LONG>(inside.shown.height));
}

// Windows makes no window narrower than its title bar's buttons.
TEST(aNarrowWindowKeepsItsPicturesSize) {
    const HiddenWindow window(20, 80);
    CHECK_EQUAL(runtime::desktopWindow(window.number)->shown.width, 20);
    RECT client;
    GetClientRect(window.handle(), &client);
    CHECK(client.right > 20);
}

// The scale is the screen's, so a program's 100 is 150 dots at 144 dots an inch.
TEST(aWindowMovedToAScaledScreenTakesItsScale) {
    const HiddenWindow window(100, 80);
    RECT suggested = {.left = 10, .top = 10, .right = 300, .bottom = 300};
    SendMessageW(window.handle(), WM_DPICHANGED, MAKEWPARAM(144, 144), reinterpret_cast<LPARAM>(&suggested));
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    CHECK_EQUAL(inside.shown.width, 150);
    CHECK_EQUAL(inside.shown.height, 120);
    runtime::caracalWindowFill(window.number, 99, 79, 100, 80, 255, 0, 0);
    window.show();
    CHECK_EQUAL(inside.shown.dots[150 * 120 - 1], red);
}

TEST(aKeyIsPressedForOneFrame) {
    const HiddenWindow window(100, 80);
    window.postKey(VK_LEFT);
    window.show();
    CHECK(window.pressed(VK_LEFT));
    CHECK(!window.pressed(VK_RIGHT));
    window.show();
    CHECK(!window.pressed(VK_LEFT));
}

TEST(aKeyHeldDownIsPressedOnce) {
    const HiddenWindow window(100, 80);
    window.postKey(VK_LEFT, true);
    window.show();
    CHECK(!window.pressed(VK_LEFT));
}

// Two windows, each with keys and a picture of its own.
TEST(aKeyGoesToItsOwnWindow) {
    const HiddenWindow first(100, 80);
    const HiddenWindow second(60, 40);
    second.postKey(VK_UP);
    first.show();
    second.show();
    CHECK(!first.pressed(VK_UP));
}

TEST(aClosedWindowIsNoLongerOpen) {
    const HiddenWindow window(100, 80);
    CHECK(runtime::caracalWindowIsOpen(window.number) != 0);
    PostMessageW(window.handle(), WM_CLOSE, 0, 0);
    window.show();
    CHECK(runtime::caracalWindowIsOpen(window.number) == 0);
    // Drawing on goes nowhere, as a program's loop ends only when it asks.
    runtime::caracalWindowFill(window.number, 0, 0, 100, 80, 255, 0, 0);
    window.show();
    CHECK(!window.pressed(VK_LEFT));
}

// As animate does at its end, where the program goes on.
TEST(aProgramClosesItsOwnWindow) {
    const HiddenWindow window(100, 80);
    const HiddenWindow other(100, 80);
    const HWND handle = window.handle();
    runtime::caracalWindowClose(window.number);
    CHECK(runtime::caracalWindowIsOpen(window.number) == 0);
    CHECK(IsWindow(handle) == 0);
    CHECK(runtime::caracalWindowIsOpen(other.number) != 0);
    // One closed already, and a number that is no window's.
    runtime::caracalWindowClose(window.number);
    runtime::caracalWindowClose(1000);
    // Its number goes to the next one opened, never the other's.
    const HiddenWindow next(60, 40);
    CHECK_EQUAL(next.number, window.number);
    CHECK_EQUAL(runtime::desktopWindow(next.number)->shown.width, 60);
    CHECK_EQUAL(runtime::desktopWindow(other.number)->shown.width, 100);
}

TEST(aStrokeIsDrawnInItsWindow) {
    const HiddenWindow window(100, 80);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    const auto dotAt = [&inside](double x, double y) {
        return inside.shown
            .dots[static_cast<int>(y * inside.scale) * inside.shown.width + static_cast<int>(x * inside.scale)];
    };
    runtime::caracalWindowStroke(window.number, 20, 20, 60, 20, 5, 255, 0, 0);
    window.show();
    CHECK_EQUAL(dotAt(40, 20), red);
    CHECK_EQUAL(dotAt(17, 20), red);
    CHECK_EQUAL(dotAt(63, 20), red);
    CHECK_EQUAL(dotAt(40, 30), black);
    PostMessageW(window.handle(), WM_CLOSE, 0, 0);
    window.show();
    // Closed, it has no picture to draw in.
    runtime::caracalWindowStroke(window.number, 20, 20, 60, 20, 5, 255, 0, 0);
    CHECK(runtime::caracalWindowIsOpen(window.number) == 0);
}

// So a test can run a game nobody is there to close.
// Until the frame is shown: squares and strokes alike, the dots a square's edges would have.
TEST(aClippedWindowIsDrawnInOnlyThere) {
    const HiddenWindow window(100, 80);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    // The red dots of the frame shown: how many, and whether any lies outside the box.
    const auto redsWithin = [&inside](double left, double top, double right, double bottom) {
        const auto edge = [&inside](double place) { return static_cast<int>(std::floor(place * inside.scale + 0.5)); };
        int within = 0;
        int beyond = 0;
        for (int row = 0; row < inside.shown.height; ++row) {
            for (int column = 0; column < inside.shown.width; ++column) {
                const bool isWithin =
                    column >= edge(left) && column < edge(right) && row >= edge(top) && row < edge(bottom);
                const bool isRed = inside.shown.dots[row * inside.shown.width + column] != black;
                within += isRed && isWithin ? 1 : 0;
                beyond += isRed && !isWithin ? 1 : 0;
            }
        }
        const int all = (edge(right) - edge(left)) * (edge(bottom) - edge(top));
        return std::pair(within == all, beyond);
    };
    const auto draw = [&window](bool square) {
        if (square) {
            runtime::caracalWindowFill(window.number, -10, -10, 200, 200, 255, 0, 0);
        } else {
            runtime::caracalWindowStroke(window.number, 0, 0, 100, 80, 200, 255, 0, 0);
        }
    };
    for (const bool square : {true, false}) {
        runtime::caracalWindowClip(window.number, 20, 30, 60, 45);
        draw(square);
        window.show();
        CHECK(redsWithin(20, 30, 60, 45) == std::pair(true, 0));
        // The next frame is whole again.
        draw(square);
        window.show();
        CHECK(redsWithin(0, 0, 100, 80) == std::pair(true, 0));
        // One reaching out of the window ends at its edge, and one turned round holds nothing.
        runtime::caracalWindowClip(window.number, 50, -10, 1e300, 40);
        draw(square);
        window.show();
        CHECK(redsWithin(50, 0, 100, 40) == std::pair(true, 0));
        runtime::caracalWindowClip(window.number, 60, 45, 20, 30);
        draw(square);
        window.show();
        CHECK(redsWithin(0, 0, 0, 0) == std::pair(true, 0));
    }
    // A thin stroke's faded dots stay inside too; and a window that isn't there has nothing to clip.
    runtime::caracalWindowClip(window.number, 20, 30, 60, 45);
    runtime::caracalWindowStroke(window.number, 0, 37, 100, 38, 0.3, 255, 0, 0);
    window.show();
    CHECK_EQUAL(redsWithin(20, 30, 60, 45).second, 0);
    runtime::caracalWindowClip(1000, 0, 0, 1, 1);
}

TEST(aWindowGivenAMostOfFramesClosesAfterThem) {
    const HiddenWindow window(100, 80, 2);
    window.show();
    CHECK(runtime::caracalWindowIsOpen(window.number) != 0);
    window.show();
    CHECK(runtime::caracalWindowIsOpen(window.number) == 0);
}

TEST(aProgramsWindowClosesAfterItsFrames) {
    pipeline::Settings settings = hidden();
    settings.lower.windowFrames = 5;
    const ProgramRun run = buildAndRun("windowFrames", R"(window := Window(100, 80)
frames := 0
while window.isOpen() do
    window.show(framesPerSecond = 0)
    frames += 1
print(frames)
)",
                                       {}, settings);
    CHECK_EQUAL(run.output, "5\n");
}

TEST(aNumberThatIsNoWindowsIsNeverOpen) {
    CHECK(runtime::caracalWindowIsOpen(0) == 0);
    CHECK(runtime::caracalWindowIsOpen(-1) == 0);
    CHECK(runtime::caracalWindowIsOpen(1000) == 0);
}

// As in a graph: y grows up, and (0, 0) is the bottom left corner until the program places it.
TEST(aSquareStandsOnItsCornerCountedFromTheOrigin) {
    const std::string filled = filledBy("windowOrigin", R"(plain := Window(100, 80)
plain.square((1, 2.5), 30, ink)
middle := Window(100, 80, origin = (50, 40))
middle.square((0, 0), 10, ink)
middle.square((-10, -10), 10, ink)
middle.origin = (20, 0)
middle.square(corner = (0, 0), side = 10, color = ink)
Place := struct
    x: f64
    y: f64
placed := Window(100, 80, origin = Place(1, 2))
placed.square(Place(3, 4), 5, ink)
)");
    CHECK_EQUAL(filled, R"(1.0 47.5 31.0 77.5 255 0 0
50.0 30.0 60.0 40.0 255 0 0
40.0 40.0 50.0 50.0 255 0 0
20.0 70.0 30.0 80.0 255 0 0
4.0 69.0 9.0 74.0 255 0 0
)");
}

// A line is told as its two ends and half its thickness, a circle as a line of no length.
TEST(aLineAndACircleAreCountedFromTheOrigin) {
    const std::string drawn = filledBy("windowLines", R"(plain := Window(100, 80)
plain.line((0, 0), (10, 20.5), 3, ink)
plain.circle((30, 20), 12, (1, 2, 3))
middle := Window(100, 80, origin = (50, 40))
middle.line(start = (-10, 5), end = (0, 0), thickness = 1, color = (4, 5, 6))
middle.circle(center = (0, -10), radius = 2.5, color = ink)
Place := struct
    x: f64
    y: f64
middle.line(Place(1, 2), Place(3, 4), 2, ink)
middle.circle(Place(1, 2), 3, ink)
)");
    CHECK_EQUAL(drawn, R"(0.0 80.0 10.0 59.5 1.5 255 0 0
30.0 60.0 30.0 60.0 12.0 1 2 3
40.0 35.0 50.0 40.0 0.5 4 5 6
50.0 50.0 50.0 50.0 2.5 255 0 0
51.0 38.0 53.0 36.0 1.0 255 0 0
51.0 38.0 51.0 38.0 3.0 255 0 0
)");
}

// The one's right and top are the other's left and bottom to the last digit, so no line of dots opens between them.
TEST(squaresSideBySideShareAnEdgeExactly) {
    const std::string filled = filledBy("windowEdges", R"(window := Window(100, 80, origin = (0.1, 0.1))
window.square((0.1, 0.1), 0.4, ink)
window.square((0.1 + 0.4, 0.1 + 0.4), 0.4, ink)
)");
    CHECK_EQUAL(filled, R"(0.2 79.4 0.6 79.8 255 0 0
0.6 79.0 1.0 79.4 255 0 0
)");
}

TEST(aProgramDrawsInAWindow) {
    const ProgramRun run = buildAndRun("desktopWindow", R"(green := (40, 200, 80)
window := Window(100, 80)
frames := 0
while window.isOpen() and frames < 3 do
    window.square((1, 2.5), 30, green)
    window.square(corner = (40, 2), side = 30, color = (255, 0, 0))
    window.line((10, 10), (90, 70), 3, green)
    window.circle((50, 40), 12, green)
    window.show(framesPerSecond = 0)
    frames += 1
print(frames, window.width, window.isOpen(), window.pressedLeft())
print(window.pressedRight(), window.pressedUp(), window.pressedDown(), window.pressedSpace())
)",
                                       {}, hidden());
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "3 100 true false\nfalse false false false\n");
    CHECK_EQUAL(run.exitCode, 0ul);
}

// Whatever its own code is, the struct with that name is the program's.
TEST(aProgramMayHaveAWindowOfItsOwn) {
    const ProgramRun run = buildAndRun("ownWindow", R"(Window := struct
    panes: i64

print(Window(4).panes)
)");
    CHECK_EQUAL(run.output, "4\n");
}

// As a struct of that name is the program's, so is a function.
TEST(aProgramMayHaveAFunctionCalledWindow) {
    const ProgramRun run = buildAndRun("windowFunction", R"(const width := 4
Window(panes: i64) := panes * width
print(Window(2))
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "8\n");
}

// The built-in one would take these numbers too, and open a window without a word.
TEST(aProgramMayHaveItsOwnWindowBelowItsUse) {
    const ProgramRun function = buildAndRun("windowBelow", R"(open() := Window(10, 20)
Window(a: i64, b: i64) := a * b
print(open())
)");
    CHECK_EQUAL(function.errors, "");
    CHECK_EQUAL(function.output, "200\n");
    const ProgramRun structure = buildAndRun("windowTypeBelow", R"(widened(w: Window) := Window(w.width + 1, w.height)
Window := struct
    width: i64
    height: i64
windows: List[Window] = [widened(Window(10, 20))]
print(windows)
)");
    CHECK_EQUAL(structure.errors, "");
    CHECK_EQUAL(structure.output, "[Window(width = 11, height = 20)]\n");
}

// window.car is a file of its own, which sees only its own names (docs/design/modules.md).
TEST(aProgramsConstsMayBeNamedAsTheWindowsOwnNames) {
    const ProgramRun run = buildAndRun("windowConsts", R"(const width := 100
const height := 80
const number := 7
const x := 1
const y := 2.5
const side := 30
const color := (40, 200, 80)
const framesPerSecond := 0
window := Window(width, height)
window.square((x, y), side, color)
window.show(framesPerSecond)
print(window.width, window.height, number, x, y, side, color[0], framesPerSecond)
)",
                                       {}, hidden());
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "100 80 7 1 2.5 30 40 0\n");
}

TEST(aProgramsFunctionsAndStructsMayBeNamedAsTheWindowsOwnNames) {
    const ProgramRun run = buildAndRun("windowFunctions", R"(width(a: i64) := a + 1
color(a) := (a, a, a)
side := struct
    x: f64
doubled(s: side) := s.x * 2

window := Window(width(99), 80)
window.square((1, 2), side(30).x, color(200))
window.show(framesPerSecond = 0)
print(window.width, width(1), doubled(side(3)))
)",
                                       {}, hidden());
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "100 2 6.0\n");
}

// window.car comes last, so its names are the ones in reach until each part of the program goes back to its own.
TEST(aProgramSeesItsOwnNamesBesideAWindow) {
    const ProgramRun run = buildAndRun("windowOwnNames", R"(const width := 100
const area := width * width
Cell := struct
    side: i64
HasCell := interface
    cell: Cell
    fits(self, other: Cell) -> bool
Room := struct
    cell: Cell = Cell(width)
    implements HasCell
    fits(self, other: Cell) := other.side <= width
sideOf(cell: Cell) := cell.side + width
neverCalled(extra) := sideOf(Cell(width)) + extra
window := Window(width, 80)
print(area, sideOf(Cell(1)), Room().fits(Cell(200)), window.width)
)",
                                       {}, hidden());
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "10000 101 false 100\n");
}

// A body waits while the window's methods and defaults it needs are checked, then sees its own file's names again.
TEST(aBodyUsingAWindowKeepsItsOwnFilesNames) {
    const ProgramRun run = buildAndRun("windowInBodies", R"(const width := 100
const side := 30
framed(window: Window) :=
    window.square((1, 2), side, (200, 0, 0))
    window.show(framesPerSecond = 0)
    return width + side
opened(height) :=
    window := Window(width, height)
    frame := framed(window)
    return (window, frame + side)
window, total := opened(80)
print(window.width, total, framed(window))
)",
                                       {}, hidden());
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.output, "100 160 130\n");
}

TEST(aWindowOfNoSizeStopsTheProgram) {
    const ProgramRun run = buildAndRun("windowOfNoSize", "window := Window(100, 0)\n", {}, hidden());
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
    CHECK(run.errors.starts_with("error at run time: check failed: "));
    CHECK(run.errors.find("called from program.car:1:11") != std::string::npos);
}

// Only a program with a window asks Windows for one.
TEST(aProgramWithoutAWindowCarriesNoneOfIt) {
    CHECK(bytesOf(build("noWindow", "print(42)\n").executable).find("user32.dll") == std::string::npos);
    const Built built = buildWith("withWindow", "window := Window(100, 80)\n", hidden());
    CHECK(bytesOf(built.executable).find("user32.dll") != std::string::npos);
}

// Drawn over a hundred times, as a pendulum's phase portrait is, a smooth edge stays as it was the first time.
TEST(aCurveDrawnOverAndOverKeepsItsSmoothEdge) {
    std::vector<unsigned char> parts(6 * 4, 0);
    const runtime::Cover cover = {.parts = parts.data(), .width = 6, .height = 4};
    const auto drawnTimes = [&cover](int times) {
        for (int time = 0; time < times; ++time) {
            runtime::coverStroke(cover, {.startX = 1.5, .startY = 2, .endX = 3.5, .endY = 2, .radius = 0.5}, 1.0, 1);
        }
        std::vector<std::uint32_t> dots(6 * 4, black);
        const runtime::Picture picture = {.dots = dots.data(), .width = 6, .height = 4};
        runtime::drawCover(picture, cover, 1.0, red);
        return redsOf(picture);
    };
    const std::vector<std::string> once = {"00 00 00 00 00 00 ", "00 80 80 80 00 00 ", "00 80 80 80 00 00 ",
                                           "00 00 00 00 00 00 "};
    CHECK_EQUAL(drawnTimes(1), once);
    CHECK_EQUAL(drawnTimes(100), once);
}

// Drawn once, a curve looks as a stroke does, on what is under it too; two pieces crossing cover the most of either, a
// fainter one that much less.
TEST(aCurveLooksAsItsStrokesDo) {
    std::mt19937 random(20261231);
    const auto between = [&random](double low, double high) { return low + (high - low) * (random() / 4294967296.0); };
    constexpr int width = 40;
    constexpr int height = 30;
    constexpr std::uint32_t under = 0x204060;
    int wrong = 0;
    for (int round = 0; round < 300; ++round) {
        const double scale = round % 3 == 0 ? 1.5 : 1.0;
        const auto stroke = [&between] {
            return runtime::Stroke{.startX = between(-10, 50),
                                   .startY = between(-10, 40),
                                   .endX = between(-10, 50),
                                   .endY = between(-10, 40),
                                   .radius = between(0, 4)};
        };
        const runtime::Stroke first = stroke();
        const runtime::Stroke second = stroke();
        std::vector<unsigned char> parts(width * height, 0);
        const runtime::Cover cover = {.parts = parts.data(), .width = width, .height = height};
        const double strength = round % 2 == 0 ? 1 : between(0, 1);
        runtime::coverStroke(cover, first, scale, 1);
        runtime::coverStroke(cover, second, scale, strength);
        std::vector<std::uint32_t> dots(width * height, under);
        runtime::drawCover({.dots = dots.data(), .width = width, .height = height}, cover, scale, red);
        for (int dot = 0; dot < width * height; ++dot) {
            const double x = dot % width + 0.5;
            const double y = dot / width + 0.5;
            const double covered = std::max(coveredBy(first, scale, x, y), strength * coveredBy(second, scale, x, y));
            const double wantedRed = 0x20 + (255 - 0x20) * covered;
            const double wantedBlue = 0x60 * (1 - covered);
            const bool isRight =
                std::abs((dots[dot] >> 16) - wantedRed) <= 1.5 && std::abs((dots[dot] & 0xFF) - wantedBlue) <= 1.5;
            wrong += isRight ? 0 : 1;
        }
    }
    CHECK_EQUAL(wrong, 0);
}

// Drawn on the window once and shown in every frame after, until it is taken away.
TEST(aCurveStaysFromFrameToFrame) {
    const HiddenWindow window(100, 80);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    const auto shownAt = [&](double x, double y) {
        runtime::caracalWindowDrawCurve(window.number, 0, 255, 0, 0);
        window.show();
        return inside.shown
            .dots[static_cast<int>(y * inside.scale) * inside.shown.width + static_cast<int>(x * inside.scale)];
    };
    CHECK(runtime::caracalWindowHasCurves(window.number) == 0);
    CHECK_EQUAL(shownAt(30, 20), black);
    runtime::caracalWindowAddToCurve(window.number, 0, 20, 20, 40, 20, 5, 1);
    CHECK(runtime::caracalWindowHasCurves(window.number) != 0);
    CHECK_EQUAL(shownAt(30, 20), red);
    runtime::caracalWindowAddToCurve(window.number, 0, 40, 20, 60, 20, 5, 1);
    CHECK_EQUAL(shownAt(30, 20), red);
    CHECK_EQUAL(shownAt(50, 20), red);
    runtime::caracalWindowClearCurves(window.number);
    CHECK(runtime::caracalWindowHasCurves(window.number) == 0);
    CHECK_EQUAL(shownAt(30, 20), black);
    // Begun again after that, with nothing of the old one.
    runtime::caracalWindowAddToCurve(window.number, 0, 40, 60, 60, 60, 5, 1);
    CHECK_EQUAL(shownAt(50, 60), red);
    CHECK_EQUAL(shownAt(50, 20), black);
}

// Each in its own colour, the one drawn last above, and all gone at once.
TEST(aWindowKeepsSeveralCurves) {
    const HiddenWindow window(100, 80);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    constexpr std::uint32_t blue = 0x0000FF;
    const auto shownAt = [&](double x, double y) {
        runtime::caracalWindowDrawCurve(window.number, 0, 255, 0, 0);
        runtime::caracalWindowDrawCurve(window.number, 20, 0, 0, 255);
        // One with no stroke, and one past them all.
        runtime::caracalWindowDrawCurve(window.number, 7, 0, 255, 0);
        runtime::caracalWindowDrawCurve(window.number, 1000, 0, 255, 0);
        window.show();
        return inside.shown
            .dots[static_cast<int>(y * inside.scale) * inside.shown.width + static_cast<int>(x * inside.scale)];
    };
    runtime::caracalWindowAddToCurve(window.number, 0, 20, 20, 80, 20, 5, 1);
    CHECK_EQUAL(shownAt(30, 20), red);
    // Far past the first, which is still there.
    runtime::caracalWindowAddToCurve(window.number, 20, 50, 10, 50, 70, 5, 1);
    CHECK_EQUAL(shownAt(30, 20), red);
    CHECK_EQUAL(shownAt(50, 60), blue);
    CHECK_EQUAL(shownAt(50, 20), blue);
    runtime::caracalWindowAddToCurve(window.number, 0, 20, 40, 30, 40, 5, 1);
    CHECK_EQUAL(shownAt(25, 40), red);
    CHECK_EQUAL(shownAt(50, 60), blue);
    runtime::caracalWindowClearCurves(window.number);
    CHECK(runtime::caracalWindowHasCurves(window.number) == 0);
    CHECK_EQUAL(shownAt(30, 20), black);
    CHECK_EQUAL(shownAt(50, 60), black);
}

TEST(aCurveStaysWithinTheClip) {
    const HiddenWindow window(100, 80);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    const auto redAt = [&inside](double x, double y) {
        return inside.shown.dots[static_cast<int>(y * inside.scale) * inside.shown.width +
                                 static_cast<int>(x * inside.scale)] == red;
    };
    runtime::caracalWindowClip(window.number, 20, 0, 60, 80);
    runtime::caracalWindowAddToCurve(window.number, 0, 0, 20, 100, 20, 5, 1);
    window.show();
    runtime::caracalWindowDrawCurve(window.number, 0, 255, 0, 0);
    window.show();
    CHECK(!redAt(10, 20));
    CHECK(redAt(30, 20));
    CHECK(!redAt(70, 20));
    // Shown through a narrower one, the curve itself unchanged.
    runtime::caracalWindowClip(window.number, 40, 0, 100, 80);
    runtime::caracalWindowDrawCurve(window.number, 0, 255, 0, 0);
    window.show();
    CHECK(!redAt(30, 20));
    CHECK(redAt(50, 20));
}

// Drawn once and forgotten, so the next is drawn in a colour of its own; crossed twice, no stronger than once.
TEST(aTrailIsForgottenOnceDrawn) {
    const HiddenWindow window(100, 80);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    const auto shownAt = [&inside](double x, double y) {
        return inside.shown
            .dots[static_cast<int>(y * inside.scale) * inside.shown.width + static_cast<int>(x * inside.scale)];
    };
    constexpr std::uint32_t blue = 0x0000FF;
    runtime::caracalWindowAddToTrail(window.number, 60, 20, 20, 20, 5);
    runtime::caracalWindowAddToTrail(window.number, 20, 40, 20, 70, 5);
    runtime::caracalWindowDrawTrail(window.number, 255, 0, 0);
    runtime::caracalWindowAddToTrail(window.number, 60, 60, 80, 60, 5);
    runtime::caracalWindowDrawTrail(window.number, 0, 0, 255);
    window.show();
    CHECK_EQUAL(shownAt(24, 20), red);
    CHECK_EQUAL(shownAt(56, 20), red);
    CHECK_EQUAL(shownAt(20, 66), red);
    CHECK_EQUAL(shownAt(70, 60), blue);
    // Nothing is left for the next frame, not at the strokes' very edges either.
    runtime::caracalWindowDrawTrail(window.number, 255, 0, 0);
    runtime::caracalWindowAddToTrail(window.number, 0, 0, 100, 80, 0);
    runtime::caracalWindowDrawTrail(window.number, 255, 0, 0);
    window.show();
    const std::uint32_t* dots = inside.shown.dots;
    CHECK_EQUAL(std::count(dots, dots + inside.shown.width * inside.shown.height, black),
                static_cast<std::ptrdiff_t>(inside.shown.width * inside.shown.height));
}

TEST(aTrailLooksAsAStrokeDoesAndCrossedNoStronger) {
    const auto pictureOf = [](const auto& drawIn) {
        const HiddenWindow window(100, 80);
        drawIn(window.number);
        window.show();
        const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
        return std::vector<std::uint32_t>(inside.shown.dots,
                                          inside.shown.dots + inside.shown.width * inside.shown.height);
    };
    const auto stroke = pictureOf([](long long number) {
        runtime::caracalWindowClip(number, 10, 0, 60, 80);
        runtime::caracalWindowStroke(number, 0, 10, 70, 60, 0.5, 255, 0, 0);
    });
    const auto trail = pictureOf([](long long number) {
        runtime::caracalWindowClip(number, 10, 0, 60, 80);
        runtime::caracalWindowAddToTrail(number, 0, 10, 70, 60, 0.5);
        runtime::caracalWindowAddToTrail(number, 0, 10, 70, 60, 0.5);
        runtime::caracalWindowDrawTrail(number, 255, 0, 0);
    });
    int wrong = 0;
    for (std::size_t dot = 0; dot < stroke.size(); ++dot) {
        wrong += std::abs(static_cast<int>(stroke[dot] >> 16) - static_cast<int>(trail[dot] >> 16)) > 2 ? 1 : 0;
    }
    CHECK_EQUAL(wrong, 0);
    CHECK(std::ranges::count_if(trail, [](std::uint32_t dot) { return dot >> 16 > 100; }) > 40);
}

// Added at one scale and not drawn, they are lost at the next; and a window closed or not there has none.
TEST(trailsAreLostWithTheirWindowsDots) {
    const HiddenWindow window(100, 80);
    runtime::caracalWindowAddToTrail(window.number, 20, 20, 60, 20, 5);
    RECT suggested = {.left = 10, .top = 10, .right = 300, .bottom = 300};
    SendMessageW(window.handle(), WM_DPICHANGED, MAKEWPARAM(72, 72), reinterpret_cast<LPARAM>(&suggested));
    CHECK(runtime::desktopWindow(window.number)->trails.parts == nullptr);
    runtime::caracalWindowAddToTrail(window.number, 90, 70, 100, 80, 5);
    runtime::caracalWindowDrawTrail(window.number, 255, 0, 0);
    window.show();
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    CHECK_EQUAL(inside.shown.dots[75 * 60 - 1], red);
    runtime::caracalWindowClose(window.number);
    runtime::caracalWindowAddToTrail(window.number, 20, 20, 60, 20, 5);
    runtime::caracalWindowDrawTrail(window.number, 255, 0, 0);
    CHECK(inside.trails.parts == nullptr);
    runtime::caracalWindowAddToTrail(1000, 20, 20, 60, 20, 5);
    runtime::caracalWindowDrawTrail(1000, 255, 0, 0);
}

// The newest grid alone is drawn, whether larger or smaller than the one before it, and one short of a number isn't.
TEST(aGridIsDrawnInItsWindow) {
    const HiddenWindow window(100, 80);
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    const auto drawnWith = [&](long long columns, long long rows, int numbers) {
        runtime::caracalWindowStartGrid(window.number, columns, rows);
        for (int number = 0; number < numbers; ++number) {
            runtime::caracalWindowAddToGrid(window.number, 3);
        }
        runtime::caracalWindowDrawGrid(window.number, 20, 20, 60, 60, -3, 3, 1);
        window.show();
        const auto at = [&inside](double x, double y) {
            return inside.shown
                .dots[static_cast<int>(y * inside.scale) * inside.shown.width + static_cast<int>(x * inside.scale)];
        };
        CHECK_EQUAL(at(10, 30), black);
        CHECK_EQUAL(at(70, 70), black);
        return at(30, 30);
    };
    constexpr std::uint32_t strongest = 0xFFF5BE;
    CHECK_EQUAL(drawnWith(2, 2, 4), strongest);
    CHECK_EQUAL(drawnWith(300, 200, 60000), strongest);
    CHECK_EQUAL(drawnWith(1, 1, 1), strongest);
    // One more than the grid has points is no part of it.
    CHECK_EQUAL(drawnWith(1, 1, 2), strongest);
    CHECK_EQUAL(drawnWith(2, 2, 3), black);
    CHECK_EQUAL(drawnWith(0, 0, 0), black);
}

TEST(aClosedWindowHasNoGrid) {
    const HiddenWindow window(100, 80);
    runtime::caracalWindowStartGrid(window.number, 1, 1);
    CHECK(runtime::desktopWindow(window.number)->gridNumbers != nullptr);
    runtime::caracalWindowClose(window.number);
    CHECK(runtime::desktopWindow(window.number)->gridNumbers == nullptr);
    runtime::caracalWindowStartGrid(window.number, 1, 1);
    runtime::caracalWindowAddToGrid(window.number, 3);
    runtime::caracalWindowDrawGrid(window.number, 0, 0, 100, 80, 0, 3, 1);
    CHECK(runtime::desktopWindow(window.number)->gridNumbers == nullptr);
    runtime::caracalWindowStartGrid(1000, 1, 1);
    runtime::caracalWindowAddToGrid(1000, 3);
    runtime::caracalWindowDrawGrid(1000, 0, 0, 100, 80, 0, 3, 1);
}

// On another screen the dots are others, so the curve has to be drawn again, and the program can ask.
TEST(aCurveIsLostWhenTheWindowsScaleChanges) {
    const HiddenWindow window(100, 80);
    runtime::caracalWindowAddToCurve(window.number, 0, 20, 20, 60, 20, 5, 1);
    RECT suggested = {.left = 10, .top = 10, .right = 300, .bottom = 300};
    SendMessageW(window.handle(), WM_DPICHANGED, MAKEWPARAM(72, 72), reinterpret_cast<LPARAM>(&suggested));
    CHECK(runtime::caracalWindowHasCurves(window.number) == 0);
    runtime::caracalWindowAddToCurve(window.number, 0, 90, 70, 100, 80, 5, 1);
    runtime::caracalWindowDrawCurve(window.number, 0, 255, 0, 0);
    window.show();
    const runtime::DesktopWindow& inside = *runtime::desktopWindow(window.number);
    CHECK_EQUAL(inside.shown.dots[75 * 60 - 1], red);
}

TEST(aClosedWindowHasNoCurve) {
    const HiddenWindow window(100, 80);
    runtime::caracalWindowAddToCurve(window.number, 0, 20, 20, 60, 20, 5, 1);
    runtime::caracalWindowClose(window.number);
    CHECK(runtime::caracalWindowHasCurves(window.number) == 0);
    runtime::caracalWindowAddToCurve(window.number, 0, 20, 20, 60, 20, 5, 1);
    runtime::caracalWindowDrawCurve(window.number, 0, 255, 0, 0);
    CHECK(runtime::caracalWindowHasCurves(window.number) == 0);
    // The next window in its place starts with none; and a window that isn't there has none.
    const HiddenWindow next(60, 40);
    CHECK(runtime::caracalWindowHasCurves(next.number) == 0);
    runtime::caracalWindowAddToCurve(1000, 0, 20, 20, 60, 20, 5, 1);
    runtime::caracalWindowClearCurves(1000);
    CHECK(runtime::caracalWindowHasCurves(1000) == 0);
}
