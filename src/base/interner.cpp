#include "base/interner.h"

namespace base {

NameId Interner::intern(std::string_view text) {
    if (auto found = idsByText.find(text); found != idsByText.end()) {
        return found->second;
    }
    const std::string_view stored = arena.store(text);
    const NameId id = texts.push(stored);
    idsByText.emplace(stored, id);
    return id;
}

} // namespace base
