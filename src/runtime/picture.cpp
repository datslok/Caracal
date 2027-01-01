#include "runtime/picture.h"

namespace runtime {

namespace {

// A dot of a Cover that is covered whole.
constexpr unsigned char fullCover = 255;

unsigned int colorPart(long long part) {
    return static_cast<unsigned int>(part < 0 ? 0 : part > 255 ? 255 : part);
}

// The dot an edge falls on, kept between two before it is made whole, as a number too large for an int can't be.
int edgeAt(double place, int first, int end) {
    const double rounded = __builtin_floor(place + 0.5);
    if (rounded >= end) {
        return end;
    }
    return rounded > first ? static_cast<int>(rounded) : first;
}

// The dots of a picture that may be drawn on: none where left isn't below right, or top below bottom.
struct Part {
    int left;
    int top;
    int right;
    int bottom;
};

Part partWithin(int width, int height, const Box& clip, double scale) {
    return {.left = edgeAt(clip.left * scale, 0, width),
            .top = edgeAt(clip.top * scale, 0, height),
            .right = edgeAt(clip.right * scale, 0, width),
            .bottom = edgeAt(clip.bottom * scale, 0, height)};
}

// The dots that a box fills.
Part partOf(const Picture& picture, const Box& box, double scale, const Box& clip) {
    const Part part = partWithin(picture.width, picture.height, clip, scale);
    return {.left = edgeAt(box.left * scale, part.left, part.right),
            .top = edgeAt(box.top * scale, part.top, part.bottom),
            .right = edgeAt(box.right * scale, part.left, part.right),
            .bottom = edgeAt(box.bottom * scale, part.top, part.bottom)};
}

void fillRow(unsigned int* dots, int from, int to, unsigned int color) {
    for (int column = from; column < to; ++column) {
        dots[column] = color;
    }
}

// Without overflowing on the way, as the squares of two large numbers would.
double lengthOf(double x, double y) {
    const double most = larger(__builtin_fabs(x), __builtin_fabs(y));
    // Asked of both, as `most` leaves out one that is nan, and then the length is nan too.
    if (x == 0 && y == 0) {
        return 0;
    }
    const double across = x / most;
    const double down = y / most;
    return most * __builtin_sqrt(across * across + down * down);
}

// The line a stroke follows, in dots, with its direction as a step of length 1.
struct Path {
    double startX;
    double startY;
    double endX;
    double endY;
    double length;
    double directionX;
    double directionY;
};

Path pathOf(const Stroke& stroke, double scale) {
    Path path = {.startX = stroke.startX * scale,
                 .startY = stroke.startY * scale,
                 .endX = stroke.endX * scale,
                 .endY = stroke.endY * scale,
                 .length = 0,
                 .directionX = 0,
                 .directionY = 0};
    path.length = lengthOf(path.endX - path.startX, path.endY - path.startY);
    if (path.length > 0) {
        path.directionX = (path.endX - path.startX) / path.length;
        path.directionY = (path.endY - path.startY) / path.length;
    }
    return path;
}

double distanceTo(const Path& path, double x, double y) {
    const double fromStartX = x - path.startX;
    const double fromStartY = y - path.startY;
    const double along = fromStartX * path.directionX + fromStartY * path.directionY;
    if (along <= 0) {
        return lengthOf(fromStartX, fromStartY);
    }
    if (along >= path.length) {
        return lengthOf(x - path.endX, y - path.endY);
    }
    return __builtin_fabs(fromStartX * path.directionY - fromStartY * path.directionX);
}

// The part of a row within some distance of the path; none where left isn't below right.
struct Span {
    double left = __builtin_inf();
    double right = -__builtin_inf();
};

void widen(Span& span, double x) {
    span.left = smaller(span.left, x);
    span.right = larger(span.right, x);
}

void widenByEnd(Span& span, double endX, double endY, double reach, double y) {
    const double away = y - endY;
    if (__builtin_fabs(away) <= reach) {
        // As two factors, since the squares of large numbers would overflow.
        const double half = __builtin_sqrt(reach - away) * __builtin_sqrt(reach + away);
        widen(span, endX - half);
        widen(span, endX + half);
    }
}

// Where the row crosses a side of the stroke, the path moved sideways by the reach.
void widenBySide(Span& span, const Path& path, double sideways, double y) {
    const double startY = path.startY + sideways * path.directionX;
    const double endY = path.endY + sideways * path.directionX;
    const bool crosses = startY != endY && smaller(startY, endY) <= y && y <= larger(startY, endY);
    if (crosses) {
        const double part = (y - startY) / (endY - startY);
        widen(span, path.startX - sideways * path.directionY + part * (path.endX - path.startX));
    }
}

// Worked out from the outline, which is two circles and two sides, so no dot outside it is looked at.
Span spanAt(const Path& path, double reach, double y) {
    Span span;
    widenByEnd(span, path.startX, path.startY, reach, y);
    widenByEnd(span, path.endX, path.endY, reach, y);
    widenBySide(span, path, reach, y);
    widenBySide(span, path, -reach, y);
    return span;
}

unsigned int mixedPart(unsigned int under, unsigned int over, int shift, double covered) {
    const double from = under >> shift & 0xFF;
    const double to = over >> shift & 0xFF;
    return static_cast<unsigned int>(from + (to - from) * covered + 0.5) << shift;
}

unsigned int mixed(unsigned int under, unsigned int over, double covered) {
    return mixedPart(under, over, 16, covered) | mixedPart(under, over, 8, covered) |
           mixedPart(under, over, 0, covered);
}

/*
 * Every dot of the part that the stroke touches: `shade(row, column, covered)` for one partly covered, and
 * `fill(row, from, to)` for those covered whole. A dot's cover falls from full to none over one dot at the edge, by its
 * middle's distance from the path. The dots well inside are filled without asking for it, so a large circle costs about
 * what a square does.
 */
template <typename Shade, typename Fill>
void eachDotOf(const Stroke& stroke, double scale, const Part& part, const Shade& shade, const Fill& fill) {
    const Path path = pathOf(stroke, scale);
    const double radius = stroke.radius * scale;
    // False for nan too. The length is finite only where both ends are.
    const bool draws = radius > 0 && __builtin_isfinite(radius) && __builtin_isfinite(path.length);
    if (!draws) {
        return;
    }
    const double reach = radius + 0.5;
    // One thinner than a dot is never more than its thickness, so it fades.
    const double mostCovered = smaller(2 * radius, 1);
    const int top = edgeAt(smaller(path.startY, path.endY) - reach, part.top, part.bottom);
    const int bottom = edgeAt(larger(path.startY, path.endY) + reach, part.top, part.bottom);
    for (int row = top; row < bottom; ++row) {
        const double y = row + 0.5;
        const auto shadeEach = [&](int from, int to) {
            for (int column = from; column < to; ++column) {
                const double covered = smaller(reach - distanceTo(path, column + 0.5, y), mostCovered);
                if (covered > 0) {
                    shade(row, column, covered);
                }
            }
        };
        const Span touched = spanAt(path, reach, y);
        const int left = edgeAt(touched.left, part.left, part.right);
        const int right = edgeAt(touched.right, part.left, part.right);
        // Empty for a thin stroke, whose every dot is shaded.
        const Span full = radius > 0.5 ? spanAt(path, radius - 0.5, y) : Span();
        const int fullLeft = edgeAt(full.left, part.left, part.right);
        const int fullRight = edgeAt(full.right, part.left, part.right);
        if (fullLeft >= fullRight) {
            shadeEach(left, right);
            continue;
        }
        shadeEach(left, fullLeft);
        fill(row, fullLeft, fullRight);
        shadeEach(fullRight, right);
    }
}

// A colour's three parts apart in one number, 21 bits each, so that two colours are mixed in one go and not part by
// part as `mixed` does: a surface has a colour to mix for every dot of the window.
constexpr int partBits = 21;

constexpr unsigned long long spread(unsigned int color) {
    return static_cast<unsigned long long>(color >> 16 & 0xFF) << 2 * partBits |
           static_cast<unsigned long long>(color >> 8 & 0xFF) << partBits | (color & 0xFF);
}

// A grid's colours at zero, a third, two thirds and all of the strongest (docs/design/shapes.md).
constexpr unsigned long long fire[] = {spread(0x000000), spread(0x96190A), spread(0xFF8214), spread(0xFFF5BE)};
constexpr unsigned long long ice[] = {spread(0x000000), spread(0x0F3296), spread(0x3CAAFF), spread(0xEBFAFF)};
constexpr int colorSteps = 3;

// From -1, the strongest ice, to 1, the strongest fire.
unsigned int fireOrIce(double strength) {
    const unsigned long long* colors = strength < 0 ? ice : fire;
    const double place = colorSteps * __builtin_fabs(strength);
    const int below = place < colorSteps ? static_cast<int>(place) : colorSteps - 1;
    // In 4,096ths, which leaves each part room in its bits.
    constexpr int shareBits = 12;
    constexpr unsigned long long whole = 1 << shareBits;
    constexpr unsigned long long halves = (1ull << 2 * partBits | 1ull << partBits | 1) * (whole / 2);
    const auto share = static_cast<unsigned long long>(static_cast<int>((place - below) * whole + 0.5));
    const unsigned long long sum = colors[below] * (whole - share) + colors[below + 1] * share + halves;
    const auto part = [sum](int shift) { return static_cast<unsigned int>(sum >> (shift + shareBits) & 0xFF); };
    return part(2 * partBits) << 16 | part(partBits) << 8 | part(0);
}

// The two of a grid's rows or columns that a place lies between, and how far it is towards the second; one alone where
// the numbers aren't blended.
struct Between {
    int first;
    int second;
    double part;
};

// How a grid's rows or columns lie over the picture's dots: where the first dot's middle is, counted in them, and how
// far it is to the next dot's. Worked out once, as a division for every dot would take most of the time.
struct GridSide {
    double start;
    double step;
    int last;
};

Between betweenAt(const GridSide& side, int dot, bool isSmooth) {
    const int last = side.last;
    const double place = larger(0, smaller(side.start + side.step * dot, last));
    if (!isSmooth) {
        const int nearest = static_cast<int>(place + 0.5);
        return {.first = nearest, .second = nearest, .part = 0};
    }
    const int first = static_cast<int>(place);
    return {.first = first, .second = first < last ? first + 1 : last, .part = place - first};
}

// Kept so that endless ones can be blended; nan stays nan.
double blendable(double number) {
    constexpr double most = 1e300;
    return number > most ? most : number < -most ? -most : number;
}

double blended(double first, double second, double part) {
    return first * (1 - part) + second * part;
}

} // namespace

unsigned int colorOf(long long red, long long green, long long blue) {
    return colorPart(red) << 16 | colorPart(green) << 8 | colorPart(blue);
}

void fillBox(const Picture& picture, const Box& box, double scale, unsigned int color, const Box& clip) {
    // False for nan too.
    const bool hasSize = box.left < box.right && box.top < box.bottom;
    if (!hasSize) {
        return;
    }
    const Part part = partOf(picture, box, scale, clip);
    for (int row = part.top; row < part.bottom; ++row) {
        unsigned int* dots = picture.dots + static_cast<long long>(row) * picture.width;
        fillRow(dots, part.left, part.right, color);
    }
}

void drawGrid(const Picture& picture, const Grid& grid, const Box& box, double scale, const GridLook& look,
              const Box& clip) {
    const double width = box.right - box.left;
    const double height = box.bottom - box.top;
    // False for nan too.
    const bool hasSize = width > 0 && height > 0 && __builtin_isfinite(width) && __builtin_isfinite(height);
    if (!hasSize || grid.columns < 1 || grid.rows < 1) {
        return;
    }
    const double darkest = larger(look.low, smaller(0, look.high));
    const double strongest = larger(look.high - darkest, darkest - look.low);
    const int lastColumn = grid.columns - 1;
    const int lastRow = grid.rows - 1;
    const GridSide across = {.start = (0.5 / scale - box.left) / width * lastColumn,
                             .step = lastColumn / (width * scale),
                             .last = lastColumn};
    const GridSide up = {
        .start = (box.bottom - 0.5 / scale) / height * lastRow, .step = -lastRow / (height * scale), .last = lastRow};
    const Part part = partOf(picture, box, scale, clip);
    for (int row = part.top; row < part.bottom; ++row) {
        const Between rows = betweenAt(up, row, look.isSmooth);
        const double* lower = grid.numbers + static_cast<long long>(rows.first) * grid.columns;
        const double* upper = grid.numbers + static_cast<long long>(rows.second) * grid.columns;
        const auto numberIn = [&](int column) {
            return blended(blendable(lower[column]), blendable(upper[column]), rows.part);
        };
        unsigned int* dots = picture.dots + static_cast<long long>(row) * picture.width;
        // Of the two columns the dots lie between, asked for only when they change.
        int first = -1;
        double left = 0;
        double right = 0;
        for (int column = part.left; column < part.right; ++column) {
            const Between columns = betweenAt(across, column, look.isSmooth);
            if (columns.first != first) {
                first = columns.first;
                left = numberIn(columns.first);
                right = numberIn(columns.second);
            }
            const double number = blended(left, right, columns.part);
            if (!__builtin_isnan(number)) {
                const double kept = larger(look.low, smaller(number, look.high));
                dots[column] = fireOrIce(strongest > 0 ? (kept - darkest) / strongest : 0);
            }
        }
    }
}

void drawStroke(const Picture& picture, const Stroke& stroke, double scale, unsigned int color, const Box& clip) {
    const auto rowOf = [&picture](int row) { return picture.dots + static_cast<long long>(row) * picture.width; };
    eachDotOf(
        stroke, scale, partWithin(picture.width, picture.height, clip, scale),
        [&](int row, int column, double covered) {
            unsigned int& dot = rowOf(row)[column];
            dot = mixed(dot, color, covered);
        },
        [&](int row, int from, int to) { fillRow(rowOf(row), from, to, color); });
}

void coverStroke(const Cover& cover, const Stroke& stroke, double scale, double strength, const Box& clip) {
    const auto rowOf = [&cover](int row) { return cover.parts + static_cast<long long>(row) * cover.width; };
    const auto keepMost = [&](int row, int column, double covered) {
        unsigned char& most = rowOf(row)[column];
        const auto part = static_cast<unsigned char>(covered * strength * fullCover + 0.5);
        most = part > most ? part : most;
    };
    eachDotOf(stroke, scale, partWithin(cover.width, cover.height, clip, scale), keepMost,
              [&](int row, int from, int to) {
                  for (int column = from; column < to; ++column) {
                      keepMost(row, column, 1);
                  }
              });
}

void drawCover(const Picture& picture, const Cover& cover, double scale, unsigned int color, const Box& clip) {
    const Part part = partWithin(picture.width, picture.height, clip, scale);
    for (int row = part.top; row < part.bottom; ++row) {
        const long long start = static_cast<long long>(row) * picture.width;
        for (int column = part.left; column < part.right; ++column) {
            const unsigned char covered = cover.parts[start + column];
            // Most dots of a plot hold no curve.
            if (covered != 0) {
                unsigned int& dot = picture.dots[start + column];
                dot = mixed(dot, color, covered / static_cast<double>(fullCover));
            }
        }
    }
}

void clearCover(const Cover& cover, double scale, const Box& box) {
    const Part part = partWithin(cover.width, cover.height, box, scale);
    for (int row = part.top; row < part.bottom; ++row) {
        unsigned char* parts = cover.parts + static_cast<long long>(row) * cover.width;
        for (int column = part.left; column < part.right; ++column) {
            parts[column] = 0;
        }
    }
}

} // namespace runtime
