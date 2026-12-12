#include "runtime/lists.h"

namespace runtime {

namespace {

template <bool checked>
void grow(Heap* heap, ListParts* list, Size elementBytes) {
    // Past this many elements, a doubled room's bytes, rounded up to a block, would not fit in a Size.
    const Size mostElements = ~Size{0} / 4 / elementBytes;
    if (list->room > mostElements / 2) {
        heap->outOfMemory(heap->handlerContext, ~Size{0});
        return;
    }
    const Size room = listRoomFor(list->room == 0 ? 1 : list->room * 2, elementBytes);
    const Size bytes = room * elementBytes;
    void* block = nullptr;
    if constexpr (checked) {
        block =
            list->room == 0
                ? caracalAllocateChecked(heap, bytes, static_cast<unsigned int>(reinterpret_cast<Size>(list->elements)))
                : caracalAllocateCheckedLike(heap, bytes, list->elements);
    } else {
        block = caracalAllocate(heap, bytes);
    }
    if (block == nullptr) {
        return;
    }
    if (list->room != 0) {
        __builtin_memcpy(block, list->elements, list->length * elementBytes);
        if constexpr (checked) {
            caracalFreeChecked(heap, list->elements, list->room * elementBytes);
        } else {
            caracalFree(heap, list->elements, list->room * elementBytes);
        }
    }
    list->elements = block;
    list->room = room;
}

} // namespace

extern "C" {

void caracalListGrow(Heap* heap, ListParts* list, Size elementBytes) {
    grow<false>(heap, list, elementBytes);
}

void caracalListGrowChecked(Heap* heap, ListParts* list, Size elementBytes) {
    grow<true>(heap, list, elementBytes);
}
}

} // namespace runtime
