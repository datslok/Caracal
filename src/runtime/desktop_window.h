#pragma once

#include "runtime/picture.h"

/*
 * A window on the screen, asked of Windows directly (docs/architecture/desktop-window.md); the slices the compiler
 * calls windows are something else. src/runtime/window.car, the struct programs use, calls the functions below.
 */
namespace runtime {

// Windows' own structures, laid out in desktop_window.cpp.
struct WindowKind;
struct WindowMessage;
struct WindowPaint;
struct WindowEdges;
struct PictureKind;

using WindowHandle = void*;
using HandleMessage = long long (*)(WindowHandle window, unsigned int message, unsigned long long word, long long data);

// Windows' calls, passed in by the program as StackWalking is (runtime/stack_table.h): every call into Windows stays
// listed in src/lower/windows_calls.cpp. In desktopCallNames' order.
struct DesktopCalls {
    int (*setDpiAwareness)(void* context);
    unsigned int (*dotsAnInch)();
    unsigned int (*dotsAnInchOf)(WindowHandle window);
    unsigned short (*registerClass)(const WindowKind* kind);
    WindowHandle (*createWindow)(unsigned int extraStyle, const wchar_t* kind, const wchar_t* title, unsigned int style,
                                 int x, int y, int width, int height, WindowHandle parent, void* menu, void* program,
                                 void* data);
    int (*destroyWindow)(WindowHandle window);
    int (*showWindow)(WindowHandle window, int how);
    int (*bringToFront)(WindowHandle window);
    int (*adjustEdges)(WindowEdges* edges, unsigned int style, int hasMenu, unsigned int extraStyle,
                       unsigned int dotsAnInch);
    int (*moveWindow)(WindowHandle window, WindowHandle after, int x, int y, int width, int height, unsigned int flags);
    HandleMessage handleByDefault;
    int (*peekMessage)(WindowMessage* message, WindowHandle window, unsigned int first, unsigned int last,
                       unsigned int remove);
    int (*translateMessage)(const WindowMessage* message);
    long long (*dispatchMessage)(const WindowMessage* message);
    unsigned int (*waitForMessage)(unsigned int count, void* const* handles, unsigned int milliseconds,
                                   unsigned int wakeFor, unsigned int flags);
    void* (*loadCursor)(void* program, const wchar_t* name);
    void* (*beginPaint)(WindowHandle window, WindowPaint* paint);
    int (*endPaint)(WindowHandle window, const WindowPaint* paint);
    void* (*getSurface)(WindowHandle window);
    int (*releaseSurface)(WindowHandle window, void* surface);
    int (*copyPicture)(void* surface, int x, int y, int width, int height, int fromX, int fromY, int fromWidth,
                       int fromHeight, const void* dots, const PictureKind* kind, unsigned int colors,
                       unsigned int how);
    void* (*stockObject)(int which);
    void* (*allocate)(void* where, unsigned long long bytes, unsigned int how, unsigned int protection);
    int (*free)(void* start, unsigned long long bytes, unsigned int how);
    int (*ticks)(long long* count);
    int (*ticksASecond)(long long* count);
    void* (*createTimer)(void* security, const wchar_t* name, unsigned int flags, unsigned int access);
    int (*setTimer)(void* timer, const long long* due, int period, void* done, void* data, int wakesComputer);
};

struct DesktopCallName {
    const char* library;
    const char* function;
};

inline constexpr DesktopCallName desktopCallNames[] = {
    {"user32.dll", "SetProcessDpiAwarenessContext"},
    {"user32.dll", "GetDpiForSystem"},
    {"user32.dll", "GetDpiForWindow"},
    {"user32.dll", "RegisterClassW"},
    {"user32.dll", "CreateWindowExW"},
    {"user32.dll", "DestroyWindow"},
    {"user32.dll", "ShowWindow"},
    {"user32.dll", "SetForegroundWindow"},
    {"user32.dll", "AdjustWindowRectExForDpi"},
    {"user32.dll", "SetWindowPos"},
    {"user32.dll", "DefWindowProcW"},
    {"user32.dll", "PeekMessageW"},
    {"user32.dll", "TranslateMessage"},
    {"user32.dll", "DispatchMessageW"},
    {"user32.dll", "MsgWaitForMultipleObjectsEx"},
    {"user32.dll", "LoadCursorW"},
    {"user32.dll", "BeginPaint"},
    {"user32.dll", "EndPaint"},
    {"user32.dll", "GetDC"},
    {"user32.dll", "ReleaseDC"},
    {"gdi32.dll", "StretchDIBits"},
    {"gdi32.dll", "GetStockObject"},
    {"kernel32.dll", "VirtualAlloc"},
    {"kernel32.dll", "VirtualFree"},
    {"kernel32.dll", "QueryPerformanceCounter"},
    {"kernel32.dll", "QueryPerformanceFrequency"},
    {"kernel32.dll", "CreateWaitableTimerExW"},
    {"kernel32.dll", "SetWaitableTimer"},
};
static_assert(sizeof(desktopCallNames) / sizeof(DesktopCallName) == sizeof(DesktopCalls) / sizeof(void*));

// The most windows a program may have, one the user closed counted, and the longest side of one, in its own units
// (window.car says it too).
inline constexpr int mostWindows = 16;
inline constexpr long long longestWindowSide = 16384;

// The keys Windows numbers from 0 to 255.
inline constexpr int keyCount = 256;

// Holds nothing, and grows to hold what it is given.
inline constexpr Box nowhere = {
    .left = __builtin_inf(), .top = __builtin_inf(), .right = -__builtin_inf(), .bottom = -__builtin_inf()};

struct DesktopWindow {
    // None once closed.
    WindowHandle handle = nullptr;
    long long width = 0;
    long long height = 0;
    // Dots for each of the program's units: 1.5 on a screen at 150%.
    double scale = 1.0;
    // What the program draws, and the last finished frame, which the screen shows.
    Picture drawn;
    Picture shown;
    // The curves kept from frame to frame, each as large as the pictures; one has no parts before its first stroke, and
    // there are none once cleared.
    Cover* curves = nullptr;
    long long curveRoom = 0;
    // The trails added since they were last drawn, as large as the pictures too, and the box all of them lie in, in the
    // program's units: nothing outside it is covered.
    Cover trails;
    Box trailsBox = nowhere;
    // The numbers of the grid to be drawn next, row by row; its memory is kept for the one after it.
    double* gridNumbers = nullptr;
    long long gridRoom = 0;
    long long gridCount = 0;
    int gridColumns = 0;
    int gridRows = 0;
    // Where it may draw until the frame is shown, in its own units, as the scale may change meanwhile.
    Box clip = everywhere;
    // Keys pressed since the frame before.
    bool pressed[keyCount] = {};
    // When the next frame is due, in ticks; 0 before the first.
    long long nextFrame = 0;
    // The frames left before it closes by itself; 0 for one only the user closes.
    int framesLeft = 0;
    // Given back by the program, so the next one opened may take its place and number.
    bool isFree = false;
};

// The window with that number, from 1 in the order opened; null for no window.
DesktopWindow* desktopWindow(long long number);

extern "C" {

// Opens a window whose inside has this size and gives its number, 0 when it can't. For tests, `visible` is 0
// and it closes by itself after `mostFrames`, unless that is 0.
long long caracalWindowOpen(const DesktopCalls* calls, int visible, int mostFrames, long long width, long long height);

// Whether it is still open: 0 once the user has closed it.
int caracalWindowIsOpen(long long number);

// Fills the box between these edges, counted from the inside's top left corner.
void caracalWindowFill(long long number, double left, double top, double right, double bottom, long long red,
                       long long green, long long blue);

// Draws a line between two points with round ends, everything within the radius of it; a circle where the two are one.
// Counted as above.
void caracalWindowStroke(long long number, double startX, double startY, double endX, double endY, double radius,
                         long long red, long long green, long long blue);

// Keeps what is drawn from now on within the box between these edges, until the frame is shown. Counted as above.
void caracalWindowClip(long long number, double left, double top, double right, double bottom);

// Adds a stroke to the window's curve of that number, from 0 on, which stays from frame to frame until all are cleared.
// Counted as above, and kept within the clip.
void caracalWindowAddToCurve(long long number, long long curve, double startX, double startY, double endX, double endY,
                             double radius, double strength);

// Draws the curve as it is so far in the frame.
void caracalWindowDrawCurve(long long number, long long curve, long long red, long long green, long long blue);

// Whether there is any curve: 0 before the first stroke, once cleared, and after the window moved to a screen of
// another scale, where it has to be drawn anew.
int caracalWindowHasCurves(long long number);

void caracalWindowClearCurves(long long number);

// Adds a stroke to the window's trails, which are kept until they are drawn. Counted as above, and kept within the
// clip.
void caracalWindowAddToTrail(long long number, double startX, double startY, double endX, double endY, double radius);

// Draws the trails added so far in the frame, as one however often they cross, and forgets them.
void caracalWindowDrawTrail(long long number, long long red, long long green, long long blue);

// Begins a grid of numbers in place of the one before, and adds its next number: row by row, the lowest row first.
void caracalWindowStartGrid(long long number, long long columns, long long rows);
void caracalWindowAddToGrid(long long number, double value);

// Draws the grid, once it has all its numbers, in the box between these edges, counted as above. Its colours go from
// `low` to `high`; where `smooth` is 0, each dot has the nearest point's.
void caracalWindowDrawGrid(long long number, double left, double top, double right, double bottom, double low,
                           double high, long long smooth);

// Whether the key, by Windows' number, was pressed since the frame before; one held down counts once.
int caracalWindowPressed(long long number, long long key);

// Shows what was drawn, answers Windows, and waits for the next frame's time on a steady beat; 0 or less a second
// waits for nothing. What is drawn next starts from black.
void caracalWindowShow(long long number, double framesPerSecond);

// Closes it, if the user hasn't, and gives its number back: whoever calls this uses it no more.
void caracalWindowClose(long long number);
}

} // namespace runtime
