#pragma once

#include "base/index.h"
#include "base/text_arena.h"

#include <cstddef>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace base {

using NameId = Index<struct NameTag>;

// Each name stored once and then handled as a small number, so comparing two names compares two numbers. Numbers
// follow the order names are first seen (rule 9).
class Interner {
public:
    NameId intern(std::string_view text);

    // The name's number if it has been seen, without adding it.
    std::optional<NameId> find(std::string_view text) const;

    std::string_view text(NameId id) const {
        return texts[id];
    }

    std::size_t size() const {
        return texts.size();
    }

private:
    TextArena arena;
    IndexVector<NameId, std::string_view> texts;
    // Only looked up, never walked, so its hash order can't reach the output (rule 9). Its keys point into the arena.
    std::unordered_map<std::string_view, NameId> idsByText;
};

} // namespace base
