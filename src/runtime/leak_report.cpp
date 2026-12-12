#include "runtime/leak_report.h"

#include "runtime/write_text.h"

// No standard headers here: the target has no C library.

namespace runtime {

namespace {

void writeLiteral(WriteError write, const char* text) {
    unsigned int length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    write(text, length);
}

void writeCount(WriteError write, Size count) {
    char digits[groupedDigitsMost];
    write(digits, static_cast<unsigned int>(writeGroupedDigits(count, digits)));
}

// "1 block, 64 bytes, a List[bool] made at …", or "1,000 blocks, 32,000 bytes in all, each a List[f64] made at …".
void writeLine(WriteError write, const LeakCount& count, const char* text, unsigned int textLength) {
    writeLiteral(write, leakLineStart);
    writeCount(write, count.blocks);
    const bool many = count.blocks > 1;
    writeLiteral(write, many ? " blocks, " : " block, ");
    writeCount(write, count.bytes);
    writeLiteral(write, many ? " bytes in all, each " : " bytes, ");
    write(text, textLength);
    writeLiteral(write, "\n");
}

Size roundUp(Size bytes, Size step) {
    return (bytes + step - 1) / step * step;
}

} // namespace

extern "C" bool caracalReportLeaks(Heap* heap, const LeakPlaces* places, WriteError write) {
    if (places->placeCount == 0) {
        return false;
    }
    const Size countBytes = roundUp(places->placeCount * sizeof(LeakCount), smallChunkBytes);
    auto* counts = static_cast<LeakCount*>(heap->pages.take(heap->pages.context, countBytes, smallChunkBytes));
    if (counts == nullptr) {
        heap->outOfMemory(heap->handlerContext, countBytes);
        return false;
    }
    // The page source gives zeroed pages, so every count starts at nothing.
    caracalCountLeaks(heap, counts, places->placeCount);
    bool leaked = false;
    for (unsigned int index = 0; index < places->placeCount; ++index) {
        const LeakPlace& place = leakPlaceList(places)[index];
        if (counts[place.place].blocks == 0) {
            continue;
        }
        leaked = true;
        writeLine(write, counts[place.place], leakPlaceTexts(places) + place.text, place.textLength);
    }
    heap->pages.give(heap->pages.context, counts, countBytes);
    return leaked;
}

} // namespace runtime
