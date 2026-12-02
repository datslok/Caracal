#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace check {

/*
 * "Did you mean `fib`?" as Rust picks it (docs/research/PARSER_AND_ERRORS.md): a name differing only in capitals
 * first, else the closest within suggestionLimit edits, ties going to the earliest candidate. The caller lists the
 * candidates in the order they were defined (rule 9), so the cost grows with the names in reach.
 */
std::optional<std::size_t> closestName(std::string_view typed, std::span<const std::string_view> candidates);

// Edits between two names, counted in characters: an insertion, a deletion, a change, or two neighbours swapped
// (restricted Damerau-Levenshtein), so `fbi` is one edit from `fib`.
std::size_t editDistance(std::string_view first, std::string_view second);

// Rust's limit: a third of the typed name's characters, at least one. One edit up to 5 characters, 2 for 6 to 8.
std::size_t suggestionLimit(std::size_t characters);

} // namespace check
