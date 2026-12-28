#include "source/source_files.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <system_error>

namespace source {

namespace {

std::vector<std::uint32_t> lineStartsOf(std::string_view text) {
    std::vector<std::uint32_t> starts = {0};
    for (std::uint32_t offset = 0; offset < text.size(); ++offset) {
        if (text[offset] == '\n') {
            starts.push_back(offset + 1);
        }
    }
    return starts;
}

// UTF-8's continuation bytes are 10xxxxxx; every other byte starts a character.
std::uint32_t charactersIn(std::string_view text) {
    return static_cast<std::uint32_t>(
        std::ranges::count_if(text, [](char byte) { return (static_cast<unsigned char>(byte) & 0xC0) != 0x80; }));
}

diagnostics::Diagnostic cannotRead(std::string message) {
    return {.kind = diagnostics::Kind::cannotReadFile, .span = std::nullopt, .message = std::move(message)};
}

} // namespace

std::optional<FileId> SourceFiles::load(const std::filesystem::path& path, diagnostics::Collector& collector) {
    const std::string shown = path.generic_string();
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        collector.report(cannotRead(std::format("file `{}` doesn't exist", shown)));
        return std::nullopt;
    }
    if (std::filesystem::is_directory(path, error)) {
        collector.report(cannotRead(std::format("`{}` is a folder, not a file", shown)));
        return std::nullopt;
    }
    std::ifstream stream(path, std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (!stream && !stream.eof()) {
        collector.report(cannotRead(std::format("file `{}` couldn't be read", shown)));
        return std::nullopt;
    }
    return add(shown, std::move(text), collector);
}

std::optional<FileId> SourceFiles::add(std::string name, std::string text, diagnostics::Collector& collector) {
    // The file needs a position per byte and one for its end.
    if (text.size() >= positionLimit || positionLimit - text.size() - 1 < nextStart) {
        collector.report(
            {.kind = diagnostics::Kind::sourceTooLarge,
             .span = std::nullopt,
             .message = std::format("`{}` doesn't fit: the source files add up to more than 4 GiB", name)});
        return std::nullopt;
    }
    const base::Position start = {.value = nextStart};
    nextStart += static_cast<std::uint32_t>(text.size()) + 1;
    std::vector<std::uint32_t> lineStarts = lineStartsOf(text);
    return files.push(
        {.name = std::move(name), .text = std::move(text), .start = start, .lineStarts = std::move(lineStarts)});
}

FileId SourceFiles::fileAt(base::Position position) const {
    // The last file starting at or before the position; files are added in order, so their starts are sorted.
    std::uint32_t low = 0;
    std::uint32_t high = static_cast<std::uint32_t>(files.size());
    while (high - low > 1) {
        const std::uint32_t middle = low + (high - low) / 2;
        if (files[FileId{.value = middle}].start <= position) {
            low = middle;
        } else {
            high = middle;
        }
    }
    return FileId{.value = low};
}

Location SourceFiles::locate(base::Position position) const {
    const FileId fileId = fileAt(position);
    const File& file = files[fileId];
    const std::uint32_t offset = position.value - file.start.value;
    const auto after = std::ranges::upper_bound(file.lineStarts, offset);
    const std::uint32_t lineStart = *(after - 1);
    const std::string_view before = std::string_view(file.text).substr(lineStart, offset - lineStart);
    return {.file = fileId,
            .line = static_cast<std::uint32_t>(after - file.lineStarts.begin()),
            .column = charactersIn(before) + 1};
}

diagnostics::Place SourceFiles::place(base::Position position) const {
    const Location location = locate(position);
    const File& file = files[location.file];
    const std::uint32_t byteInFile = position.value - file.start.value;
    return {.fileName = file.name,
            .line = location.line,
            .column = location.column,
            .byteInFile = byteInFile,
            .byteInLine = byteInFile - file.lineStarts[location.line - 1],
            .lineText = lineText(location.file, location.line)};
}

std::string_view SourceFiles::line(base::Position inFile, std::uint32_t line) const {
    return lineText(fileAt(inFile), line);
}

std::string_view SourceFiles::textAt(base::Span span) const {
    const File& file = files[fileAt(span.start)];
    return std::string_view(file.text).substr(span.start.value - file.start.value, span.length);
}

std::string_view SourceFiles::lineText(FileId fileId, std::uint32_t line) const {
    const File& file = files[fileId];
    const std::uint32_t start = file.lineStarts[line - 1];
    const std::uint32_t end =
        line < file.lineStarts.size() ? file.lineStarts[line] : static_cast<std::uint32_t>(file.text.size());
    std::string_view text = std::string_view(file.text).substr(start, end - start);
    if (text.ends_with('\n')) {
        text.remove_suffix(1);
    }
    if (text.ends_with('\r')) {
        text.remove_suffix(1);
    }
    return text;
}

} // namespace source
