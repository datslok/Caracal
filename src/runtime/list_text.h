#pragma once

// The text of a printed list, gathered in a buffer and written a chunk at a time (docs/design/list-printing.md).

#include "runtime/print_list.h"
#include "runtime/runtime.h"
#include "runtime/write_text.h"

namespace runtime {

static_assert(listTextBytes > 2 * cellTextBytes, "a list's text holds the longest number with room to gather more");

// A grid column's width in characters, at most cellTextBytes.
using ColumnWidth = unsigned short;

// The list's text so far, written out whenever the next number might not fit.
class ListText {
public:
    explicit ListText(WriteOutput write, bool all = false) : all(all), write(write) {}

    // Whether the lists inside are printed whole too, `print(grid, all = true)`.
    const bool all;

    char* room() {
        if (used > listTextBytes - cellTextBytes) {
            flush();
        }
        return text + used;
    }

    void wrote(int length) {
        used += static_cast<unsigned int>(length);
    }

    void word(const char* bytes) {
        wrote(writeWord(bytes, room()));
    }

    // Bytes of any length, such as a struct's name.
    void add(const char* bytes, unsigned int length) {
        while (length > 0) {
            const unsigned int most = cellTextBytes;
            const unsigned int count = length < most ? length : most;
            char* to = room();
            for (unsigned int index = 0; index < count; ++index) {
                to[index] = bytes[index];
            }
            used += count;
            bytes += count;
            length -= count;
        }
    }

    // From here each number in a row goes through endCell: measured first, its column's width kept in `widths`, zeros
    // so far, then pushed right to that width (print_aligned.cpp).
    void measureColumns(ColumnWidth* to) {
        widths = to;
        measuring = true;
    }

    void alignColumns(ColumnWidth* from) {
        widths = from;
        measuring = false;
    }

    bool hasColumns() const {
        return widths != nullptr;
    }

    // The number gathered since `start`, which room() gave, stands in `column`. room() left space for the
    // longest, so it lies in the buffer whole, pushed right too.
    void endCell(char* start, Size column) {
        const int length = static_cast<int>(text + used - start);
        if (measuring) {
            if (length > widths[column]) {
                widths[column] = static_cast<ColumnWidth>(length);
            }
            return;
        }
        used += static_cast<unsigned int>(pushRight(length, widths[column], start) - length);
    }

    // Whether a list inside this one is cut to its ends.
    bool cutsInside(Size length) const {
        return !all && length > rowSummaryPast;
    }

    void flush() {
        if (trying) {
            // Wider than a line by far: the buffer was nearly full.
            overflowed = true;
        } else if (used > 0) {
            write(text, used);
        }
        used = 0;
    }

    // From an empty buffer, gathers text that may be taken back: `keepLine` if it fits on a line, `dropLine` if not.
    void tryLine() {
        trying = true;
        overflowed = false;
    }

    void keepLine() {
        trying = false;
    }

    void dropLine() {
        trying = false;
        used = 0;
    }

    // Whether a line being tried is wider than one already.
    bool tooWide() const {
        return trying && (overflowed || characters() > listLineWidth);
    }

private:
    // UTF-8's characters: every byte but those that go on with one.
    unsigned int characters() const {
        unsigned int count = 0;
        for (unsigned int index = 0; index < used; ++index) {
            if ((static_cast<unsigned char>(text[index]) & 0xC0) != 0x80) {
                ++count;
            }
        }
        return count;
    }

    WriteOutput write;
    unsigned int used = 0;
    bool trying = false;
    bool overflowed = false;
    ColumnWidth* widths = nullptr;
    bool measuring = false;
    char text[listTextBytes];
};

// What goes around a list's elements: on one line, or an element a line.
struct ListLayout {
    const char* open;
    const char* between;
    const char* close;
};

inline constexpr ListLayout oneLine = {.open = "[", .between = ", ", .close = "]"};
inline constexpr ListLayout elementALine = {.open = "[\n    ", .between = ",\n    ", .close = "\n]"};

// `gatherElement(index)` gathers the element at `index`; a summary skips all but the ends and says how many there
// are. Stops early once a line being tried is too wide.
template <typename Gather>
void gatherList(ListText& text, Size length, bool summary, const ListLayout& layout, Gather gatherElement) {
    text.word(layout.open);
    for (Size index = 0; index < length; ++index) {
        if (summary && index == listSummaryEnds) {
            text.word(layout.between);
            text.word("...");
            index = length - listSummaryEnds;
        }
        if (index > 0) {
            text.word(layout.between);
        }
        gatherElement(index);
        if (text.tooWide()) {
            return;
        }
    }
    text.word(layout.close);
    if (summary) {
        text.word(" (");
        text.wrote(writeGroupedDigits(length, text.room()));
        text.word(" elements)");
    }
}

// The column a number of a grid's row stands in. The last ones of a row cut to its ends have columns of their own,
// after every other: they line up with other cut rows' only, as the dots stand before them.
inline Size columnOf(Size index, Size length, bool summary) {
    const Size firstOfEnd = length - listSummaryEnds;
    return summary && index >= firstOfEnd ? rowSummaryPast + (index - firstOfEnd) : index;
}

// The character after the list, unless it is 0, and the last chunk written.
inline void endList(ListText& text, int ending) {
    if (ending != 0) {
        *text.room() = static_cast<char>(ending);
        text.wrote(1);
    }
    text.flush();
}

} // namespace runtime
