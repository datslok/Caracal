#pragma once

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

namespace base {

// Text stored in large blocks that never move, so a view handed out stays valid as long as the arena lives. One
// allocation per block instead of one per string.
class TextArena {
public:
    static constexpr std::size_t blockBytes = 64 * 1024;

    std::string_view store(std::string_view text);

private:
    std::vector<std::unique_ptr<char[]>> blocks;
    char* nextFree = nullptr;
    std::size_t freeBytes = 0;
};

} // namespace base
