#include "runtime/picture.h"

namespace runtime {

namespace {

unsigned int colorPart(long long part) {
    return static_cast<unsigned int>(part < 0 ? 0 : part > 255 ? 255 : part);
}

// The dot an edge falls on, kept in the picture before it is made whole, as a number too large for an int can't be.
int edgeAt(double place, int end) {
    const double rounded = __builtin_floor(place + 0.5);
    if (rounded >= end) {
        return end;
    }
    return rounded > 0 ? static_cast<int>(rounded) : 0;
}

} // namespace

unsigned int colorOf(long long red, long long green, long long blue) {
    return colorPart(red) << 16 | colorPart(green) << 8 | colorPart(blue);
}

void fillBox(const Picture& picture, const Box& box, double scale, unsigned int color) {
    // False for nan too.
    const bool hasSize = box.width > 0 && box.height > 0;
    if (!hasSize || box.x != box.x || box.y != box.y) {
        return;
    }
    const int left = edgeAt(box.x * scale, picture.width);
    const int right = edgeAt((box.x + box.width) * scale, picture.width);
    const int top = edgeAt(box.y * scale, picture.height);
    const int bottom = edgeAt((box.y + box.height) * scale, picture.height);
    for (int row = top; row < bottom; ++row) {
        unsigned int* dots = picture.dots + static_cast<long long>(row) * picture.width;
        for (int column = left; column < right; ++column) {
            dots[column] = color;
        }
    }
}

} // namespace runtime
