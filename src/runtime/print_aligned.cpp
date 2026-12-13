#include "runtime/print_aligned.h"

#include "runtime/list_text.h"
#include "runtime/runtime.h"

namespace runtime {

namespace {

// How many columns the longest row has. Cut rows need no more than a fixed few (columnOf).
Size columnsOf(const ListParts* rows, Size length, bool all) {
    if (!all) {
        return rowSummaryPast + listSummaryEnds;
    }
    Size most = 0;
    for (Size index = 0; index < length; ++index) {
        most = rows[index].length > most ? rows[index].length : most;
    }
    return most;
}

// 2 KB of widths; more columns than this, which only `all = true` shows, take pages.
constexpr Size columnsOnStack = 1000;
static_assert(columnsOnStack >= rowSummaryPast + listSummaryEnds, "a summary's widths lie on the stack");

void writeNothing(const char* /*bytes*/, unsigned int /*length*/) {}

} // namespace

extern "C" {

void caracalPrintAligned(const ListParts* rows, Size length, GatherElement gatherRow, int decimals, bool all,
                         bool aligned, int ending, WriteOutput write, Heap* heap) {
    if (!aligned || length == 0) {
        caracalPrintRows(rows, length, sizeof(ListParts), gatherRow, decimals, all, ending, write);
        return;
    }
    const bool summary = !all && length > rowSummaryPast;
    const Size columns = columnsOf(rows, length, all);
    ColumnWidth few[columnsOnStack] = {};
    ColumnWidth* widths = few;
    // Pages of the system's own, as a block of the heap would need the checked heap's
    // calls in a test build; they come zeroed.
    const bool takesPages = columns > columnsOnStack;
    const Size pageBytes = columns * sizeof(ColumnWidth);
    if (takesPages) {
        widths = static_cast<ColumnWidth*>(heap->pages.take(heap->pages.context, pageBytes, smallChunkBytes));
        if (widths == nullptr) {
            heap->outOfMemory(heap->handlerContext, pageBytes, nullptr, 0);
            return;
        }
    }
    const auto gatherGrid = [&](ListText& text) {
        gatherList(text, length, summary, elementALine, [&](Size index) { gatherRow(rows + index, decimals, &text); });
    };
    {
        ListText measured(writeNothing, all);
        measured.measureColumns(widths);
        gatherGrid(measured);
    }
    ListText text(write, all);
    text.alignColumns(widths);
    gatherGrid(text);
    endList(text, ending);
    if (takesPages) {
        heap->pages.give(heap->pages.context, widths, pageBytes);
    }
}
}

} // namespace runtime
