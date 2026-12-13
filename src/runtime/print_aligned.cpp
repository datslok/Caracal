#include "runtime/print_aligned.h"

#include "runtime/list_text.h"
#include "runtime/runtime.h"

namespace runtime {

namespace {

// The numbers shown of the longest row shown: how many columns there are.
Size columnsShown(const ListParts* rows, Size length, bool summary, bool all) {
    Size most = 0;
    for (Size index = 0; index < length; ++index) {
        if (summary && index == listSummaryEnds) {
            index = length - listSummaryEnds;
        }
        const bool rowSummary = !all && rows[index].length > listSummaryPast;
        const Size shown = rowSummary ? 2 * listSummaryEnds : rows[index].length;
        most = shown > most ? shown : most;
    }
    return most;
}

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
    const Size columns = columnsShown(rows, length, summary, all);
    ColumnWidth few[listSummaryPast] = {};
    ColumnWidth* widths = few;
    // Only `all = true` shows more. Pages of the system's own, as a block of the heap would need the checked heap's
    // calls in a test build; they come zeroed.
    const bool takesPages = columns > listSummaryPast;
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
