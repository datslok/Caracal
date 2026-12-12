#pragma once

/*
 * Growing a list (docs/design/lists.md): a full list's room doubles, its elements copied into a new block and the old
 * block freed. A list always asks the heap for its room times its element's size, so it frees its block with that size.
 */

#include "runtime/allocator.h"
#include "runtime/runtime.h"

namespace runtime {

// The longest text caracalSizeText writes: 20 digits, the point and one, " EB".
inline constexpr unsigned int sizeTextBytes = 32;

// A list variable's three numbers, as programs lay them out: where its elements are, how many, room for how many.
struct ListParts {
    void* elements;
    Size length;
    Size room;
};

// The room for at least `wanted` elements: one cache line's worth, at least one element, then all of the block the
// heap gives anyway. The caller makes sure `wanted` elements' bytes fit in a Size.
inline Size listRoomFor(Size wanted, Size elementBytes) {
    const Size firstRoom = firstListRoomBytes / elementBytes;
    Size elements = wanted > firstRoom ? wanted : firstRoom;
    if (elements == 0) {
        elements = 1;
    }
    return caracalBlockBytes(elements * elementBytes) / elementBytes;
}

// An empty list has no block; in a test build its pointer holds the place that made the list, so its first block is
// reported there (the user's choice, docs/design/heap.md).
inline void* emptyListPlace(unsigned int place) {
    return reinterpret_cast<void*>(Size{place});
}

extern "C" {

// Doubles a full list's room, or gives an empty one its first; on running out of memory the heap's handler is called
// with the note and the list is left as it was.
void caracalListGrow(Heap* heap, ListParts* list, const ListNote* note);

// The same in a test build: the new block is recorded with the place and stack that made the list.
void caracalListGrowChecked(Heap* heap, ListParts* list, const ListNote* note);

// `xs.reserve(wanted)`: room for `wanted` elements in all, as much as the heap's block holds, never doubled; a list
// with that much room already is left as it is (the user's choices, docs/design/lists.md).
void caracalListReserve(Heap* heap, ListParts* list, Size wanted, const ListNote* note);
void caracalListReserveChecked(Heap* heap, ListParts* list, Size wanted, const ListNote* note);

// `xs.shrinkToFit()`: the smallest block that holds the elements; an empty list gives its block back, as `[]` has
// none (docs/design/lists.md).
void caracalListShrink(Heap* heap, ListParts* list, const ListNote* note);
void caracalListShrinkChecked(Heap* heap, ListParts* list, const ListNote* note);

// `xs.copy()`: `list` holds xs's three numbers, and gets a block of its own with the same elements, its room as a
// written list's; none when there are no elements. A test build's is made at the place numbered `place`.
void caracalListCopy(Heap* heap, ListParts* list, const ListNote* note);
void caracalListCopyChecked(Heap* heap, ListParts* list, unsigned int place, const ListNote* note);

// "1.6 GB": a size in bytes for a message, with one decimal in KB to EB, 1 KB being 1000 bytes, or whole below that,
// "512 bytes". Writes at most sizeTextBytes into `text` and returns how many.
unsigned int caracalSizeText(double bytes, char* text);
}

} // namespace runtime
