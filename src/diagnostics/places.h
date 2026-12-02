#pragma once

#include "base/position.h"

#include <cstdint>
#include <string_view>

namespace diagnostics {

// A position as a person reads it: the file, its line and column from 1, the column counting characters.
struct Place {
    std::string_view fileName;
    std::uint32_t line = 1;
    std::uint32_t column = 1;
    // From the file's start and from the line's, in bytes, from 0: for tools, and to cut the line.
    std::uint32_t byteInFile = 0;
    std::uint32_t byteInLine = 0;
    std::string_view lineText;
};

/*
 * Where positions are, asked by the printer. The loaded files live in source/, a layer above, which answers this
 * (Carbon's converter), so printing needs no file of its own here.
 */
class Places {
public:
    virtual ~Places() = default;
    virtual Place place(base::Position position) const = 0;
    // Another line of the file holding `inFile`, without its line ending; lines count from 1.
    virtual std::string_view line(base::Position inFile, std::uint32_t line) const = 0;
};

} // namespace diagnostics
