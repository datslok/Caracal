#include "runtime/print_rows.h"

#include "runtime/list_text.h"
#include "runtime/runtime.h"
#include "runtime/write_text.h"

namespace runtime {

extern "C" {

// Tried on one line first: the buffer holds the try, so a short list is gathered once, and a long one gives up after
// a line's worth.
void caracalPrintRows(const void* elements, Size length, Size elementBytes, GatherElement gatherElement, int decimals,
                      bool all, int ending, WriteOutput write) {
    ListText text(write, all);
    const bool summary = !all && length > rowSummaryPast;
    const auto gather = [&](Size index) {
        gatherElement(static_cast<const char*>(elements) + index * elementBytes, decimals, &text);
    };
    text.tryLine();
    gatherList(text, length, summary, oneLine, gather);
    if (text.tooWide()) {
        text.dropLine();
        gatherList(text, length, summary, elementALine, gather);
    } else {
        text.keepLine();
    }
    endList(text, ending);
}

void caracalPrintGathered(const void* value, GatherElement gather, int decimals, bool all, int ending,
                          WriteOutput write) {
    ListText text(write, all);
    gather(value, decimals, &text);
    endList(text, ending);
}

void caracalGatherList(ListText* text, const void* elements, Size length, Size elementBytes,
                       GatherElement gatherElement, int decimals) {
    const bool summary = text->cutsInside(length);
    const auto gather = [&](Size index) {
        gatherElement(static_cast<const char*>(elements) + index * elementBytes, decimals, text);
    };
    if (!text->hasColumns()) {
        gatherList(*text, length, summary, oneLine, gather);
        return;
    }
    gatherList(*text, length, summary, oneLine, [&](Size index) {
        char* start = text->room();
        gather(index);
        text->endCell(start, columnOf(index, length, summary));
    });
}

void caracalGatherText(ListText* text, const char* bytes, unsigned int length) {
    text->add(bytes, length);
}

void caracalGatherSigned(ListText* text, long long value) {
    text->wrote(writeSigned(value, text->room()));
}

void caracalGatherUnsigned(ListText* text, unsigned long long value) {
    text->wrote(writeDigits(value, text->room()));
}

void caracalGatherBool(ListText* text, bool value) {
    text->word(value ? "true" : "false");
}

void caracalGatherDecimal(ListText* text, double value) {
    text->wrote(caracalFormatDecimal(value, text->room()));
}

void caracalGatherF32(ListText* text, float value) {
    text->wrote(caracalFormatF32(value, text->room()));
}

void caracalGatherFixed(ListText* text, double value, int decimals) {
    text->wrote(caracalFormatFixed(value, decimals, text->room()));
}
}

} // namespace runtime
