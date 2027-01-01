#include "runtime/desktop_window.h"

// No standard headers here: the target has no C library. Windows' numbers and structures are winuser.h's, wingdi.h's
// and winnt.h's.

namespace runtime {

struct WindowKind {
    unsigned int style;
    HandleMessage handle;
    int extraBytes;
    int extraWindowBytes;
    void* program;
    void* icon;
    void* cursor;
    void* background;
    const wchar_t* menu;
    const wchar_t* name;
};

struct WindowMessage {
    WindowHandle window;
    unsigned int message;
    unsigned long long word;
    long long data;
    unsigned int time;
    int x;
    int y;
    unsigned int reserved;
};

struct WindowEdges {
    int left;
    int top;
    int right;
    int bottom;
};

struct WindowPaint {
    void* surface;
    int erase;
    WindowEdges edges;
    int restore;
    int update;
    unsigned char reserved[32];
};

struct PictureKind {
    unsigned int bytes;
    int width;
    int height;
    unsigned short planes;
    unsigned short bitsPerDot;
    unsigned int compression;
    unsigned int imageBytes;
    int dotsPerMeterAcross;
    int dotsPerMeterDown;
    unsigned int colorsUsed;
    unsigned int colorsImportant;
    unsigned int colors[1];
};

static_assert(sizeof(WindowKind) == 72 && sizeof(WindowMessage) == 48 && sizeof(WindowPaint) == 72);

namespace {

constexpr unsigned int messagePaint = 0x000F;
constexpr unsigned int messageClose = 0x0010;
constexpr unsigned int messageKeyDown = 0x0100;
constexpr unsigned int messageDpiChanged = 0x02E0;
// In a key message's data: the key was down already, so this is it repeating.
constexpr long long keyWasDown = 1ll << 30;

// A title bar with a close and a minimise button, and edges that can't be dragged: the size is the program's.
constexpr unsigned int windowStyle = 0x00C00000 | 0x00080000 | 0x00020000;
constexpr int anyPlace = static_cast<int>(0x80000000);
constexpr int showNormally = 1;
constexpr unsigned int keepPlace = 0x0002;
constexpr unsigned int keepOrderAndFocus = 0x0004 | 0x0010;
constexpr unsigned int removeMessage = 1;

// What Windows fills a window with before asking for it: seen where one is wider than its picture, as Windows makes
// none narrower than its title bar's buttons.
constexpr int blackBrush = 4;

constexpr unsigned int copySource = 0x00CC0020;
constexpr unsigned int memoryReserveAndCommit = 0x3000;
constexpr unsigned int memoryRelease = 0x8000;
constexpr unsigned int pageReadWrite = 0x04;

constexpr unsigned int highResolutionTimer = 2;
constexpr unsigned int timerAllAccess = 0x1F0003;
constexpr unsigned int waitForEver = 0xFFFFFFFF;
constexpr unsigned int wakeForAnything = 0x04FF;
constexpr unsigned int wakeForWaitingToo = 0x0004;

// The dots an inch of a screen at 100%.
constexpr double plainDotsAnInch = 96.0;

constexpr const wchar_t* kindName = L"CaracalWindow";

DesktopCalls windowsCalls;
DesktopWindow windows[mostWindows];
int windowCount = 0;
// Null where the system has no exact timer: then waits are in whole milliseconds.
void* frameTimer = nullptr;
long long ticksASecond = 1;

// The arrow's number, which stands where its name would.
const wchar_t* arrowCursor() {
    return reinterpret_cast<const wchar_t*>(32512ull);
}

// Each screen's own scale, which the window follows by itself: DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2.
void* scalesItself() {
    return reinterpret_cast<void*>(-4ll);
}

DesktopWindow* openWindowOf(WindowHandle handle) {
    for (int index = 0; index < windowCount; ++index) {
        if (windows[index].handle == handle) {
            return &windows[index];
        }
    }
    return nullptr;
}

long long dotCount(const Picture& picture) {
    return static_cast<long long>(picture.width) * picture.height;
}

// Black, as Windows gives memory zeroed.
Picture newPicture(int width, int height) {
    Picture picture = {.dots = nullptr, .width = width, .height = height};
    picture.dots = static_cast<unsigned int*>(windowsCalls.allocate(
        nullptr, static_cast<unsigned long long>(dotCount(picture)) * 4, memoryReserveAndCommit, pageReadWrite));
    return picture;
}

void freePicture(Picture& picture) {
    if (picture.dots != nullptr) {
        windowsCalls.free(picture.dots, 0, memoryRelease);
    }
    picture = {};
}

void freeCover(Cover& cover) {
    if (cover.parts != nullptr) {
        windowsCalls.free(cover.parts, 0, memoryRelease);
    }
    cover = {};
}

// Makes the cover at its first stroke, as large as the pictures; false when there is no memory for it.
bool hasCover(const DesktopWindow& window, Cover& cover) {
    if (cover.parts == nullptr) {
        // Zeroed, so nothing is covered.
        void* parts = windowsCalls.allocate(nullptr, static_cast<unsigned long long>(dotCount(window.drawn)),
                                            memoryReserveAndCommit, pageReadWrite);
        cover = {
            .parts = static_cast<unsigned char*>(parts), .width = window.drawn.width, .height = window.drawn.height};
    }
    return cover.parts != nullptr;
}

// The curve of that number, none where it was never added to.
Cover* curveOf(const DesktopWindow& window, long long curve) {
    return curve >= 0 && curve < window.curveRoom ? &window.curves[curve] : nullptr;
}

// The same, made where there is none; null when there is no memory for it.
Cover* madeCurve(DesktopWindow& window, long long curve) {
    if (curve >= window.curveRoom) {
        // At least doubled, so adding them one by one costs no more the more there are.
        const long long room = curve < 2 * window.curveRoom ? 2 * window.curveRoom : curve + 1;
        // Zeroed, so each new one has no parts.
        auto* curves = static_cast<Cover*>(windowsCalls.allocate(
            nullptr, static_cast<unsigned long long>(room) * sizeof(Cover), memoryReserveAndCommit, pageReadWrite));
        if (curves == nullptr) {
            return nullptr;
        }
        for (long long index = 0; index < window.curveRoom; ++index) {
            curves[index] = window.curves[index];
        }
        if (window.curves != nullptr) {
            windowsCalls.free(window.curves, 0, memoryRelease);
        }
        window.curves = curves;
        window.curveRoom = room;
    }
    Cover* made = curveOf(window, curve);
    return made != nullptr && hasCover(window, *made) ? made : nullptr;
}

void freeCurves(DesktopWindow& window) {
    for (long long index = 0; index < window.curveRoom; ++index) {
        freeCover(window.curves[index]);
    }
    if (window.curves != nullptr) {
        windowsCalls.free(window.curves, 0, memoryRelease);
    }
    window.curves = nullptr;
    window.curveRoom = 0;
}

void freeCovers(DesktopWindow& window) {
    freeCurves(window);
    freeCover(window.trails);
    window.trailsBox = nowhere;
}

void freeGrid(DesktopWindow& window) {
    if (window.gridNumbers != nullptr) {
        windowsCalls.free(window.gridNumbers, 0, memoryRelease);
    }
    window.gridNumbers = nullptr;
    window.gridRoom = 0;
}

// Both pictures at a screen's scale, or false with the old ones kept when there is no memory for them.
bool takeScale(DesktopWindow& window, unsigned int dotsAnInch) {
    const double scale = dotsAnInch / plainDotsAnInch;
    const int width = static_cast<int>(static_cast<double>(window.width) * scale + 0.5);
    const int height = static_cast<int>(static_cast<double>(window.height) * scale + 0.5);
    Picture drawn = newPicture(width, height);
    Picture shown = newPicture(width, height);
    if (drawn.dots == nullptr || shown.dots == nullptr) {
        freePicture(drawn);
        freePicture(shown);
        return false;
    }
    freePicture(window.drawn);
    freePicture(window.shown);
    // Their dots are the old scale's.
    freeCovers(window);
    window.drawn = drawn;
    window.shown = shown;
    window.scale = scale;
    return true;
}

void copyToScreen(const DesktopWindow& window, void* surface) {
    const Picture& picture = window.shown;
    // A negative height: the first row is the top one.
    const PictureKind kind = {.bytes = 40,
                              .width = picture.width,
                              .height = -picture.height,
                              .planes = 1,
                              .bitsPerDot = 32,
                              .compression = 0,
                              .imageBytes = 0,
                              .dotsPerMeterAcross = 0,
                              .dotsPerMeterDown = 0,
                              .colorsUsed = 0,
                              .colorsImportant = 0,
                              .colors = {0}};
    windowsCalls.copyPicture(surface, 0, 0, picture.width, picture.height, 0, 0, picture.width, picture.height,
                             picture.dots, &kind, 0, copySource);
}

void close(DesktopWindow& window) {
    const WindowHandle handle = window.handle;
    window.handle = nullptr;
    windowsCalls.destroyWindow(handle);
    freePicture(window.drawn);
    freePicture(window.shown);
    freeCovers(window);
    freeGrid(window);
}

long long handleMessage(WindowHandle handle, unsigned int message, unsigned long long word, long long data) {
    DesktopWindow* window = openWindowOf(handle);
    // While it is being made or taken down, it isn't among them.
    if (window == nullptr) {
        return windowsCalls.handleByDefault(handle, message, word, data);
    }
    switch (message) {
    case messagePaint: {
        WindowPaint paint;
        copyToScreen(*window, windowsCalls.beginPaint(handle, &paint));
        windowsCalls.endPaint(handle, &paint);
        return 0;
    }
    case messageKeyDown:
        if ((data & keyWasDown) == 0 && word < keyCount) {
            window->pressed[word] = true;
        }
        return 0;
    case messageDpiChanged: {
        const auto* edges = reinterpret_cast<const WindowEdges*>(data);
        if (takeScale(*window, static_cast<unsigned int>(word & 0xFFFF))) {
            windowsCalls.moveWindow(handle, nullptr, edges->left, edges->top, edges->right - edges->left,
                                    edges->bottom - edges->top, keepOrderAndFocus);
        }
        return 0;
    }
    case messageClose:
        close(*window);
        return 0;
    default:
        return windowsCalls.handleByDefault(handle, message, word, data);
    }
}

void answerWindows() {
    WindowMessage message;
    while (windowsCalls.peekMessage(&message, nullptr, 0, 0, removeMessage) != 0) {
        windowsCalls.translateMessage(&message);
        windowsCalls.dispatchMessage(&message);
    }
}

long long ticksNow() {
    long long ticks = 0;
    windowsCalls.ticks(&ticks);
    return ticks;
}

// Once, before the first window.
void prepare(const DesktopCalls& calls) {
    windowsCalls = calls;
    windowsCalls.setDpiAwareness(scalesItself());
    windowsCalls.ticksASecond(&ticksASecond);
    frameTimer = windowsCalls.createTimer(nullptr, nullptr, highResolutionTimer, timerAllAccess);
    const WindowKind kind = {.style = 0,
                             .handle = handleMessage,
                             .extraBytes = 0,
                             .extraWindowBytes = 0,
                             .program = nullptr,
                             .icon = nullptr,
                             .cursor = windowsCalls.loadCursor(nullptr, arrowCursor()),
                             .background = windowsCalls.stockObject(blackBrush),
                             .menu = nullptr,
                             .name = kindName};
    windowsCalls.registerClass(&kind);
}

// The whole window's size, its title bar and edges round a picture of that size.
WindowEdges outsideOf(const Picture& picture, unsigned int dotsAnInch) {
    WindowEdges edges = {.left = 0, .top = 0, .right = picture.width, .bottom = picture.height};
    windowsCalls.adjustEdges(&edges, windowStyle, 0, 0, dotsAnInch);
    return edges;
}

// Until the time or the window's closing, answering Windows meanwhile.
void waitUntil(const DesktopWindow& window, long long time) {
    for (long long now = ticksNow(); now < time && window.handle != nullptr; now = ticksNow()) {
        const double seconds = static_cast<double>(time - now) / static_cast<double>(ticksASecond);
        // Negative: from now on, in steps of 100 ns.
        const auto due = -static_cast<long long>(seconds * 1e7) - 1;
        const bool timed =
            frameTimer != nullptr && windowsCalls.setTimer(frameTimer, &due, 0, nullptr, nullptr, 0) != 0;
        const double milliseconds = seconds * 1e3 + 1;
        const unsigned int most =
            timed || milliseconds >= waitForEver ? waitForEver : static_cast<unsigned int>(milliseconds);
        windowsCalls.waitForMessage(timed ? 1 : 0, &frameTimer, most, wakeForAnything, wakeForWaitingToo);
        answerWindows();
    }
}

/*
 * The frames' times stand on a beat of their own, so one that came a little late doesn't move the next. One late by a
 * whole frame starts the beat anew: catching up would run the game too fast.
 */
void waitForNextFrame(DesktopWindow& window, double framesPerSecond) {
    // False for nan too.
    const bool waits = framesPerSecond > 0;
    if (!waits) {
        window.nextFrame = 0;
        return;
    }
    // Under half an i64's largest, so the sums below fit: thousands of years.
    constexpr double mostTicks = 4e18;
    const double wanted = static_cast<double>(ticksASecond) / framesPerSecond;
    const auto frame = static_cast<long long>(wanted < mostTicks ? wanted : mostTicks);
    const long long now = ticksNow();
    const bool isLate = window.nextFrame == 0 || now - window.nextFrame >= frame;
    const long long due = isLate ? now + frame : window.nextFrame;
    waitUntil(window, due);
    window.nextFrame = due + frame;
}

} // namespace

DesktopWindow* desktopWindow(long long number) {
    return number >= 1 && number <= windowCount ? &windows[number - 1] : nullptr;
}

extern "C" {

long long caracalWindowOpen(const DesktopCalls* calls, int visible, int mostFrames, long long width, long long height) {
    const bool fits = width >= 1 && width <= longestWindowSide && height >= 1 && height <= longestWindowSide;
    int place = 0;
    while (place < windowCount && !windows[place].isFree) {
        ++place;
    }
    if (!fits || place == mostWindows) {
        return 0;
    }
    if (windowCount == 0) {
        prepare(*calls);
    }
    DesktopWindow& window = windows[place];
    window = {};
    // Until it is made, the place stays free.
    window.isFree = true;
    window.width = width;
    window.height = height;
    window.framesLeft = mostFrames;
    const unsigned int dotsAnInch = windowsCalls.dotsAnInch();
    if (!takeScale(window, dotsAnInch)) {
        return 0;
    }
    const WindowEdges edges = outsideOf(window.shown, dotsAnInch);
    window.handle =
        windowsCalls.createWindow(0, kindName, L"Caracal", windowStyle, anyPlace, anyPlace, edges.right - edges.left,
                                  edges.bottom - edges.top, nullptr, nullptr, nullptr, nullptr);
    if (window.handle == nullptr) {
        freePicture(window.drawn);
        freePicture(window.shown);
        return 0;
    }
    window.isFree = false;
    windowCount = place == windowCount ? windowCount + 1 : windowCount;
    // Windows may have put it on another screen than the main one, with a scale of its own.
    const unsigned int dotsAnInchThere = windowsCalls.dotsAnInchOf(window.handle);
    if (dotsAnInchThere != dotsAnInch && takeScale(window, dotsAnInchThere)) {
        const WindowEdges scaled = outsideOf(window.shown, dotsAnInchThere);
        windowsCalls.moveWindow(window.handle, nullptr, 0, 0, scaled.right - scaled.left, scaled.bottom - scaled.top,
                                keepPlace | keepOrderAndFocus);
    }
    if (visible != 0) {
        windowsCalls.showWindow(window.handle, showNormally);
        windowsCalls.bringToFront(window.handle);
    }
    return place + 1;
}

int caracalWindowIsOpen(long long number) {
    const DesktopWindow* window = desktopWindow(number);
    return window != nullptr && window->handle != nullptr ? 1 : 0;
}

void caracalWindowFill(long long number, double left, double top, double right, double bottom, long long red,
                       long long green, long long blue) {
    // A closed one's picture has no dots.
    if (const DesktopWindow* window = desktopWindow(number)) {
        fillBox(window->drawn, {.left = left, .top = top, .right = right, .bottom = bottom}, window->scale,
                colorOf(red, green, blue), window->clip);
    }
}

void caracalWindowStroke(long long number, double startX, double startY, double endX, double endY, double radius,
                         long long red, long long green, long long blue) {
    // A closed one's picture has no dots.
    if (const DesktopWindow* window = desktopWindow(number)) {
        drawStroke(window->drawn, {.startX = startX, .startY = startY, .endX = endX, .endY = endY, .radius = radius},
                   window->scale, colorOf(red, green, blue), window->clip);
    }
}

void caracalWindowClip(long long number, double left, double top, double right, double bottom) {
    if (DesktopWindow* window = desktopWindow(number)) {
        window->clip = {.left = left, .top = top, .right = right, .bottom = bottom};
    }
}

void caracalWindowAddToCurve(long long number, long long curve, double startX, double startY, double endX, double endY,
                             double radius, double strength) {
    DesktopWindow* window = desktopWindow(number);
    if (window == nullptr || window->handle == nullptr) {
        return;
    }
    if (const Cover* cover = madeCurve(*window, curve)) {
        coverStroke(*cover, {.startX = startX, .startY = startY, .endX = endX, .endY = endY, .radius = radius},
                    window->scale, strength, window->clip);
    }
}

void caracalWindowDrawCurve(long long number, long long curve, long long red, long long green, long long blue) {
    const DesktopWindow* window = desktopWindow(number);
    const Cover* cover = window != nullptr ? curveOf(*window, curve) : nullptr;
    if (cover != nullptr && cover->parts != nullptr) {
        drawCover(window->drawn, *cover, window->scale, colorOf(red, green, blue), window->clip);
    }
}

int caracalWindowHasCurves(long long number) {
    const DesktopWindow* window = desktopWindow(number);
    return window != nullptr && window->curves != nullptr ? 1 : 0;
}

void caracalWindowClearCurves(long long number) {
    if (DesktopWindow* window = desktopWindow(number)) {
        freeCurves(*window);
    }
}

void caracalWindowAddToTrail(long long number, double startX, double startY, double endX, double endY, double radius) {
    DesktopWindow* window = desktopWindow(number);
    if (window == nullptr || window->handle == nullptr || !hasCover(*window, window->trails)) {
        return;
    }
    coverStroke(window->trails, {.startX = startX, .startY = startY, .endX = endX, .endY = endY, .radius = radius},
                window->scale, 1, window->clip);
    // Its smooth edge reaches half a dot further, and the box is rounded to dots; none is larger than a unit.
    const double reach = radius + 2;
    Box& box = window->trailsBox;
    box = {.left = smaller(box.left, smaller(startX, endX) - reach),
           .top = smaller(box.top, smaller(startY, endY) - reach),
           .right = larger(box.right, larger(startX, endX) + reach),
           .bottom = larger(box.bottom, larger(startY, endY) + reach)};
}

void caracalWindowDrawTrail(long long number, long long red, long long green, long long blue) {
    DesktopWindow* window = desktopWindow(number);
    if (window != nullptr && window->trails.parts != nullptr) {
        drawCover(window->drawn, window->trails, window->scale, colorOf(red, green, blue), window->trailsBox);
        clearCover(window->trails, window->scale, window->trailsBox);
        window->trailsBox = nowhere;
    }
}

void caracalWindowStartGrid(long long number, long long columns, long long rows) {
    DesktopWindow* window = desktopWindow(number);
    if (window == nullptr || window->handle == nullptr) {
        return;
    }
    const long long points = columns * rows;
    if (points > window->gridRoom) {
        freeGrid(*window);
        window->gridNumbers = static_cast<double*>(windowsCalls.allocate(
            nullptr, static_cast<unsigned long long>(points) * sizeof(double), memoryReserveAndCommit, pageReadWrite));
        // With no memory for it, it is never drawn.
        window->gridRoom = window->gridNumbers != nullptr ? points : 0;
    }
    window->gridCount = 0;
    window->gridColumns = static_cast<int>(columns);
    window->gridRows = static_cast<int>(rows);
}

void caracalWindowAddToGrid(long long number, double value) {
    DesktopWindow* window = desktopWindow(number);
    if (window != nullptr && window->gridCount < window->gridRoom) {
        window->gridNumbers[window->gridCount++] = value;
    }
}

void caracalWindowDrawGrid(long long number, double left, double top, double right, double bottom, double low,
                           double high, long long smooth) {
    const DesktopWindow* window = desktopWindow(number);
    // A closed one has none.
    if (window == nullptr || window->gridNumbers == nullptr ||
        window->gridCount < static_cast<long long>(window->gridColumns) * window->gridRows) {
        return;
    }
    drawGrid(window->drawn, {.numbers = window->gridNumbers, .columns = window->gridColumns, .rows = window->gridRows},
             {.left = left, .top = top, .right = right, .bottom = bottom}, window->scale,
             {.low = low, .high = high, .isSmooth = smooth != 0}, window->clip);
}

int caracalWindowPressed(long long number, long long key) {
    const DesktopWindow* window = desktopWindow(number);
    return window != nullptr && key >= 0 && key < keyCount && window->pressed[key] ? 1 : 0;
}

void caracalWindowShow(long long number, double framesPerSecond) {
    DesktopWindow* window = desktopWindow(number);
    if (window == nullptr) {
        return;
    }
    for (bool& key : window->pressed) {
        key = false;
    }
    if (window->handle == nullptr) {
        return;
    }
    const Picture finished = window->drawn;
    window->drawn = window->shown;
    window->shown = finished;
    window->clip = everywhere;
    for (long long dot = 0; dot < dotCount(window->drawn); ++dot) {
        window->drawn.dots[dot] = 0;
    }
    void* surface = windowsCalls.getSurface(window->handle);
    copyToScreen(*window, surface);
    windowsCalls.releaseSurface(window->handle, surface);
    answerWindows();
    waitForNextFrame(*window, framesPerSecond);
    if (window->framesLeft > 0 && --window->framesLeft == 0 && window->handle != nullptr) {
        close(*window);
    }
}

void caracalWindowClose(long long number) {
    DesktopWindow* window = desktopWindow(number);
    if (window == nullptr) {
        return;
    }
    if (window->handle != nullptr) {
        close(*window);
    }
    window->isFree = true;
}
}

} // namespace runtime
