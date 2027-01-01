#pragma once

// A picture in memory and what is drawn into it (docs/architecture/desktop-window.md). No includes: freestanding.

namespace runtime {

inline double smaller(double a, double b) {
    return a < b ? a : b;
}

inline double larger(double a, double b) {
    return a > b ? a : b;
}

// Row by row from the top, each dot 0x00RRGGBB, as Windows takes them.
struct Picture {
    unsigned int* dots = nullptr;
    int width = 0;
    int height = 0;
};

// How much of each dot of a picture is covered, 0 to 255: a curve kept from frame to frame, with no colour yet.
struct Cover {
    unsigned char* parts = nullptr;
    int width = 0;
    int height = 0;
};

// Numbers shown as colours, row by row from the bottom; `nan` where there is none.
struct Grid {
    const double* numbers = nullptr;
    int columns = 0;
    int rows = 0;
};

// The numbers a grid's colours go from and to, and whether those between two points are blended or the nearest's.
struct GridLook {
    double low;
    double high;
    bool isSmooth;
};

// Its edges, from the picture's top left corner, in the program's units, which a scaled screen shows as more dots than
// one.
struct Box {
    double left;
    double top;
    double right;
    double bottom;
};

// Holds every picture whole, at any scale.
inline constexpr Box everywhere = {
    .left = -__builtin_inf(), .top = -__builtin_inf(), .right = __builtin_inf(), .bottom = __builtin_inf()};

// Every place within the radius of the line between two points: a line with round ends, or a circle where the two are
// one. In the same units.
struct Stroke {
    double startX;
    double startY;
    double endX;
    double endY;
    double radius;
};

// Each part from 0 to 255; one outside is taken to the nearest.
unsigned int colorOf(long long red, long long green, long long blue);

// Fills the dots of the box that lie in the picture and within the clip, whose edges fall on dots as the box's do. Each
// edge is rounded to a dot, so boxes sharing an edge meet. An edge that is nan fills nothing.
void fillBox(const Picture& picture, const Box& box, double scale, unsigned int color, const Box& clip = everywhere);

// Draws the stroke with smooth edges, a dot partly covered mixing its colour with the one there, and none outside the
// clip. A radius of 0 or less, or any number that is nan or infinite, draws nothing.
void drawStroke(const Picture& picture, const Stroke& stroke, double scale, unsigned int color,
                const Box& clip = everywhere);

// Adds the stroke to the cover, each dot keeping the most any stroke covered of it, so one drawn over and over stays as
// smooth as the first time. The strength, from 0 to 1, is how much a dot well inside is covered. Otherwise as
// drawStroke.
void coverStroke(const Cover& cover, const Stroke& stroke, double scale, double strength, const Box& clip = everywhere);

// Mixes the colour into a picture of the cover's size, by how much of each dot is covered.
void drawCover(const Picture& picture, const Cover& cover, double scale, unsigned int color,
               const Box& clip = everywhere);

// Fills the box with the grid's colours, black at zero or the end nearest to it, its outermost points on the box's
// edges. Where a number is nan, what was there stays. Otherwise as fillBox; one endlessly large draws nothing.
void drawGrid(const Picture& picture, const Grid& grid, const Box& box, double scale, const GridLook& look,
              const Box& clip = everywhere);

// Nothing within the box is covered any longer.
void clearCover(const Cover& cover, double scale, const Box& box);

} // namespace runtime
