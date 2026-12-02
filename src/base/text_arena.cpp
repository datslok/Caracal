#include "base/text_arena.h"

#include <algorithm>

namespace base {

std::string_view TextArena::store(std::string_view text) {
    if (text.size() > freeBytes) {
        // Text bigger than a block gets a block of its own size.
        const std::size_t size = std::max(text.size(), blockBytes);
        blocks.push_back(std::make_unique<char[]>(size));
        nextFree = blocks.back().get();
        freeBytes = size;
    }
    char* place = nextFree;
    std::copy(text.begin(), text.end(), place);
    nextFree += text.size();
    freeBytes -= text.size();
    return {place, text.size()};
}

} // namespace base
