#pragma once

// A picture in memory and what is drawn into it (docs/architecture/desktop-window.md). No includes: freestanding.

namespace runtime {

// Row by row from the top, each dot 0x00RRGGBB, as Windows takes them.
struct Picture {
    unsigned int* dots = nullptr;
    int width = 0;
    int height = 0;
};

// Its edges, from the picture's top left corner, in the program's units, which a scaled screen shows as more dots than
// one.
struct Box {
    double left;
    double top;
    double right;
    double bottom;
};

// Each part from 0 to 255; one outside is taken to the nearest.
unsigned int colorOf(long long red, long long green, long long blue);

// Fills the dots of the box that lie in the picture. Each edge is rounded to a dot, so boxes sharing an edge meet. An
// edge that is nan fills nothing.
void fillBox(const Picture& picture, const Box& box, double scale, unsigned int color);

} // namespace runtime
