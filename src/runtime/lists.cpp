#include "runtime/lists.h"

namespace runtime {

namespace {

// Past this many elements, a room's bytes, rounded up to a block, would not fit in a Size.
Size mostElements(Size elementBytes) {
    return ~Size{0} / 4 / elementBytes;
}

template <bool checked>
void freeBlock(Heap* heap, ListParts* list, Size elementBytes) {
    if constexpr (checked) {
        caracalFreeChecked(heap, list->elements, list->room * elementBytes);
    } else {
        caracalFree(heap, list->elements, list->room * elementBytes);
    }
}

// Moves the list's elements into a new block with room for `room`, `needed` being what was asked for, and frees the
// old one. A test build's new block keeps the list's place and stack, or an empty list's place. Running out of memory
// tells the handler the list's note and leaves the list as it was.
template <bool checked>
void moveTo(Heap* heap, ListParts* list, Size needed, Size room, const ListNote* note) {
    const Size elementBytes = note->elementBytes;
    const Size bytes = room * elementBytes;
    heap->making = {.list = note, .elements = needed};
    void* block = nullptr;
    if constexpr (checked) {
        block =
            list->room == 0
                ? caracalAllocateChecked(heap, bytes, static_cast<unsigned int>(reinterpret_cast<Size>(list->elements)))
                : caracalAllocateCheckedLike(heap, bytes, list->elements);
    } else {
        block = caracalAllocate(heap, bytes);
    }
    heap->making = {};
    if (block == nullptr) {
        return;
    }
    if (list->room != 0) {
        __builtin_memcpy(block, list->elements, list->length * elementBytes);
        freeBlock<checked>(heap, list, elementBytes);
    }
    list->elements = block;
    list->room = room;
}

template <bool checked>
void grow(Heap* heap, ListParts* list, const ListNote* note) {
    const Size elementBytes = note->elementBytes;
    if (list->room > mostElements(elementBytes) / 2) {
        heap->outOfMemory(heap->handlerContext, ~Size{0}, note, list->room * 2);
        return;
    }
    const Size needed = list->room == 0 ? 1 : list->room * 2;
    moveTo<checked>(heap, list, needed, listRoomFor(needed, elementBytes), note);
}

template <bool checked>
void reserve(Heap* heap, ListParts* list, Size wanted, const ListNote* note) {
    const Size elementBytes = note->elementBytes;
    if (wanted <= list->room) {
        return;
    }
    if (wanted > mostElements(elementBytes)) {
        heap->outOfMemory(heap->handlerContext, ~Size{0}, note, wanted);
        return;
    }
    moveTo<checked>(heap, list, wanted, caracalBlockBytes(wanted * elementBytes) / elementBytes, note);
}

// An empty list has no block, as `[]`; a test build's keeps in its pointer the place its block was made at.
template <bool checked>
void shrink(Heap* heap, ListParts* list, const ListNote* note) {
    const Size elementBytes = note->elementBytes;
    if (list->room == 0) {
        return;
    }
    if (list->length == 0) {
        void* emptied = nullptr;
        if constexpr (checked) {
            emptied = emptyListPlace(caracalBlockPlace(heap, list->elements));
        }
        freeBlock<checked>(heap, list, elementBytes);
        list->elements = emptied;
        list->room = 0;
        return;
    }
    const Size room = caracalBlockBytes(list->length * elementBytes) / elementBytes;
    if (room < list->room) {
        moveTo<checked>(heap, list, list->length, room, note);
    }
}

template <bool checked>
void copy(Heap* heap, ListParts* list, unsigned int place, const ListNote* note) {
    const void* from = list->elements;
    list->elements = checked ? emptyListPlace(place) : nullptr;
    list->room = 0;
    if (list->length == 0) {
        return;
    }
    moveTo<checked>(heap, list, list->length, listRoomFor(list->length, note->elementBytes), note);
    if (list->room != 0) {
        __builtin_memcpy(list->elements, from, list->length * note->elementBytes);
    }
}

// Writes `number`'s digits at `text` and returns how many.
unsigned int writeWhole(Size number, char* text) {
    char reversed[20];
    unsigned int count = 0;
    do {
        reversed[count++] = static_cast<char>('0' + number % 10);
        number /= 10;
    } while (number != 0);
    for (unsigned int index = 0; index < count; ++index) {
        text[index] = reversed[count - 1 - index];
    }
    return count;
}

unsigned int writeText(const char* from, char* text) {
    unsigned int count = 0;
    while (from[count] != '\0') {
        text[count] = from[count];
        ++count;
    }
    return count;
}

} // namespace

extern "C" {

void caracalListGrow(Heap* heap, ListParts* list, const ListNote* note) {
    grow<false>(heap, list, note);
}

void caracalListGrowChecked(Heap* heap, ListParts* list, const ListNote* note) {
    grow<true>(heap, list, note);
}

void caracalListReserve(Heap* heap, ListParts* list, Size wanted, const ListNote* note) {
    reserve<false>(heap, list, wanted, note);
}

void caracalListReserveChecked(Heap* heap, ListParts* list, Size wanted, const ListNote* note) {
    reserve<true>(heap, list, wanted, note);
}

void caracalListShrink(Heap* heap, ListParts* list, const ListNote* note) {
    shrink<false>(heap, list, note);
}

void caracalListShrinkChecked(Heap* heap, ListParts* list, const ListNote* note) {
    shrink<true>(heap, list, note);
}

void caracalListCopy(Heap* heap, ListParts* list, const ListNote* note) {
    copy<false>(heap, list, 0, note);
}

void caracalListCopyChecked(Heap* heap, ListParts* list, unsigned int place, const ListNote* note) {
    copy<true>(heap, list, place, note);
}

unsigned int caracalSizeText(double bytes, char* text) {
    if (bytes < 1000) {
        const auto whole = static_cast<Size>(bytes);
        const unsigned int count = writeWhole(whole, text);
        return count + writeText(whole == 1 ? " byte" : " bytes", text + count);
    }
    constexpr const char* units[] = {" KB", " MB", " GB", " TB", " PB", " EB"};
    constexpr unsigned int lastUnit = sizeof(units) / sizeof(units[0]) - 1;
    // Tenths of the unit, rounded; one that reaches 1000 of it goes on to the next. Past what a Size holds, it stays
    // there: no list asks for that much.
    double scaled = bytes / 1000;
    unsigned int unit = 0;
    while (scaled * 10 + 0.5 >= 10000 && unit < lastUnit) {
        scaled /= 1000;
        ++unit;
    }
    const double mostTenths = 1e19;
    const Size tenths =
        scaled * 10 + 0.5 >= mostTenths ? static_cast<Size>(mostTenths) : static_cast<Size>(scaled * 10 + 0.5);
    unsigned int count = writeWhole(tenths / 10, text);
    text[count++] = '.';
    text[count++] = static_cast<char>('0' + tenths % 10);
    return count + writeText(units[unit], text + count);
}
}

} // namespace runtime
