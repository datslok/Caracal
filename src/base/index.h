#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace base {

/*
 * A small number naming one thing of one kind: a name, a token, a file. Each kind has its own Tag, so a file's number
 * can't be passed where a name's is expected. Things are stored in vectors and named by these numbers instead of
 * pointers (Carbon's way, docs/LAYOUT.md): clear data flow, compact, and ordered by when things were made, never by
 * address (rule 9).
 */
template <typename Tag>
struct Index {
    std::uint32_t value = 0;

    auto operator<=>(const Index&) const = default;
};

// A vector looked up by one kind of Index only.
template <typename IndexType, typename Value>
class IndexVector {
public:
    IndexType push(Value value) {
        const IndexType index{.value = static_cast<std::uint32_t>(values.size())};
        values.push_back(std::move(value));
        return index;
    }

    Value& operator[](IndexType index) {
        return values[index.value];
    }

    const Value& operator[](IndexType index) const {
        return values[index.value];
    }

    // Drops everything from the given size on, as when a parser throws away a line it couldn't read.
    void truncate(std::size_t size) {
        values.erase(values.begin() + static_cast<std::ptrdiff_t>(size), values.end());
    }

    // Takes one out, those after it moving down.
    void remove(IndexType index) {
        values.erase(values.begin() + static_cast<std::ptrdiff_t>(index.value));
    }

    std::size_t size() const {
        return values.size();
    }

    bool empty() const {
        return values.empty();
    }

    auto begin() const {
        return values.begin();
    }

    auto end() const {
        return values.end();
    }

private:
    std::vector<Value> values;
};

} // namespace base
