#pragma once

#include "base/index.h"
#include "base/position.h"
#include "diagnostics/collector.h"
#include "diagnostics/places.h"

#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace source {

using FileId = base::Index<struct FileTag>;

// Where a position is, for a person: lines and columns from 1, a column counting characters, not bytes
// (docs/design/errors.md).
struct Location {
    FileId file;
    std::uint32_t line = 0;
    std::uint32_t column = 0;
};

/*
 * Every loaded .car file. Each gets the next stretch of positions (base/position.h) and a table of where its lines
 * start, built once as it is added, so finding a line is a binary search and a column a walk along one line.
 */
class SourceFiles : public diagnostics::Places {
public:
    // Positions are 32 bits, so all files together hold at most 4 GiB; tests pass a smaller limit.
    explicit SourceFiles(std::uint32_t positionLimit = std::numeric_limits<std::uint32_t>::max())
        : positionLimit(positionLimit) {}

    // Nothing, with a message, when the file can't be read or doesn't fit.
    std::optional<FileId> load(const std::filesystem::path& path, diagnostics::Collector& collector);

    // Text that isn't a file on disk: tests, and later the REPL.
    std::optional<FileId> add(std::string name, std::string text, diagnostics::Collector& collector);

    // Files are numbered from 0 in the order loaded.
    std::uint32_t fileCount() const {
        return static_cast<std::uint32_t>(files.size());
    }

    std::string_view name(FileId file) const {
        return files[file].name;
    }

    std::string_view text(FileId file) const {
        return files[file].text;
    }

    // The position of a file's byte; its size is the file's end.
    base::Position position(FileId file, std::uint32_t offset) const {
        return {.value = files[file].start.value + offset};
    }

    Location locate(base::Position position) const;

    // A line as written, without its line ending; lines count from 1.
    std::string_view lineText(FileId file, std::uint32_t line) const;

    // The text a span covers, in whichever file it lies.
    std::string_view textAt(base::Span span) const;

    // For printing messages (diagnostics/places.h).
    diagnostics::Place place(base::Position position) const override;
    std::string_view line(base::Position inFile, std::uint32_t line) const override;

private:
    struct File {
        std::string name;
        std::string text;
        base::Position start;
        std::vector<std::uint32_t> lineStarts;
    };

    FileId fileAt(base::Position position) const;

    base::IndexVector<FileId, File> files;
    std::uint32_t positionLimit;
    std::uint32_t nextStart = 0;
};

} // namespace source
