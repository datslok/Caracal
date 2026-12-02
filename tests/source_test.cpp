#include "test.h"

#include "base/position.h"
#include "diagnostics/collector.h"
#include "source/source_files.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace {

source::FileId added(source::SourceFiles& files, std::string name, std::string text) {
    diagnostics::Collector collector;
    const std::optional<source::FileId> id = files.add(std::move(name), std::move(text), collector);
    if (!id) {
        throw std::logic_error("a test file was refused");
    }
    return *id;
}

// Where the n-th byte of a file is, as a line and column.
source::Location locate(const source::SourceFiles& files, source::FileId file, std::uint32_t offset) {
    return files.locate(files.position(file, offset));
}

} // namespace

TEST(aFileKeepsItsNameAndText) {
    source::SourceFiles files;
    const source::FileId file = added(files, "fib.car", "x := 1\n");
    CHECK_EQUAL(files.name(file), "fib.car");
    CHECK_EQUAL(files.text(file), "x := 1\n");
}

TEST(theFirstByteIsLineOneColumnOne) {
    source::SourceFiles files;
    const source::FileId file = added(files, "a.car", "x := 1\n");
    const source::Location location = locate(files, file, 0);
    CHECK(location.file == file);
    CHECK_EQUAL(location.line, 1);
    CHECK_EQUAL(location.column, 1);
}

TEST(linesAndColumnsCountFromOne) {
    source::SourceFiles files;
    const source::FileId file = added(files, "a.car", "x := 1\ny := 2\n\nzeta := 3\n");
    CHECK_EQUAL(locate(files, file, 5).line, 1);
    CHECK_EQUAL(locate(files, file, 5).column, 6);
    CHECK_EQUAL(locate(files, file, 7).line, 2);
    CHECK_EQUAL(locate(files, file, 7).column, 1);
    CHECK_EQUAL(locate(files, file, 14).line, 3);
    CHECK_EQUAL(locate(files, file, 18).line, 4);
    CHECK_EQUAL(locate(files, file, 18).column, 4);
}

// A column counts characters, not bytes (docs/design/errors.md): θ and ² take two bytes each but one column.
TEST(aColumnCountsCharacters) {
    source::SourceFiles files;
    const std::string line = "energy := θ² + velocty";
    const source::FileId file = added(files, "sim.car", "θ := 0.5\n" + line + "\n");
    const std::uint32_t lineStart = static_cast<std::uint32_t>(std::string("θ := 0.5\n").size());
    const std::uint32_t typo = lineStart + static_cast<std::uint32_t>(line.find("velocty"));
    CHECK_EQUAL(locate(files, file, typo).line, 2);
    CHECK_EQUAL(locate(files, file, typo).column, 16);
}

TEST(anEmojiIsOneCharacter) {
    source::SourceFiles files;
    const std::string line = "print(\"🐱 \" + nmae)";
    const source::FileId file = added(files, "cat.car", line);
    CHECK_EQUAL(locate(files, file, static_cast<std::uint32_t>(line.find("nmae"))).column, 14);
}

// The end of a file is a place too: "expected an expression" at the very end needs one.
TEST(theEndOfAFileHasAPlace) {
    source::SourceFiles files;
    const source::FileId file = added(files, "a.car", "x := 1\ny :=");
    const source::Location end = locate(files, file, 11);
    CHECK(end.file == file);
    CHECK_EQUAL(end.line, 2);
    CHECK_EQUAL(end.column, 5);
}

// Each file has its own positions, so a position alone says which file it is in.
TEST(positionsTellFilesApart) {
    source::SourceFiles files;
    const source::FileId first = added(files, "a.car", "aaa\n");
    const source::FileId second = added(files, "b.car", "");
    const source::FileId third = added(files, "c.car", "c\ncc\n");
    CHECK(locate(files, first, 4).file == first);
    CHECK(locate(files, second, 0).file == second);
    CHECK(locate(files, third, 0).file == third);
    CHECK_EQUAL(locate(files, third, 3).line, 2);
    CHECK_EQUAL(locate(files, third, 3).column, 2);
    CHECK_EQUAL(locate(files, first, 4).line, 2);
}

TEST(aLineIsGivenWithoutItsEnding) {
    source::SourceFiles files;
    const source::FileId file = added(files, "a.car", "x := 1\r\ny := 2\nlast");
    CHECK_EQUAL(files.lineText(file, 1), "x := 1");
    CHECK_EQUAL(files.lineText(file, 2), "y := 2");
    CHECK_EQUAL(files.lineText(file, 3), "last");
}

// The test writes its own file, so it needs nothing from the repo (rule 7: no folder of this machine in tests.exe).
TEST(aFileIsLoadedFromDisk) {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "caracal_source_test.car";
    std::ofstream(path, std::ios::binary) << "print(42)\n";
    source::SourceFiles files;
    diagnostics::Collector collector;
    const std::optional<source::FileId> file = files.load(path, collector);
    std::filesystem::remove(path);
    REQUIRE(file.has_value());
    CHECK_EQUAL(files.text(*file), "print(42)\n");
    CHECK(collector.empty());
}

TEST(aMissingFileIsAMessageNotACrash) {
    source::SourceFiles files;
    diagnostics::Collector collector;
    const std::optional<source::FileId> file = files.load("no_such_file.car", collector);
    CHECK(!file.has_value());
    const std::vector<diagnostics::Diagnostic> messages = collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK(messages[0].kind == diagnostics::Kind::cannotReadFile);
    CHECK_EQUAL(messages[0].message, "file `no_such_file.car` doesn't exist");
    CHECK(!messages[0].span.has_value());
}

TEST(aFolderIsNotAFile) {
    source::SourceFiles files;
    diagnostics::Collector collector;
    const std::optional<source::FileId> file = files.load(std::filesystem::temp_directory_path(), collector);
    CHECK(!file.has_value());
    const std::vector<diagnostics::Diagnostic> messages = collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK(messages[0].kind == diagnostics::Kind::cannotReadFile);
    CHECK(messages[0].message.ends_with("is a folder, not a file"));
}

// Positions are 32 bits across all files, so the files together are limited to 4 GiB; testable without 4 GiB by a
// smaller limit.
TEST(tooMuchSourceIsAMessage) {
    source::SourceFiles files(/*positionLimit=*/100);
    diagnostics::Collector collector;
    CHECK(files.add("a.car", std::string(60, 'a'), collector).has_value());
    CHECK(!files.add("b.car", std::string(60, 'b'), collector).has_value());
    const std::vector<diagnostics::Diagnostic> messages = collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK(messages[0].kind == diagnostics::Kind::sourceTooLarge);
    CHECK_EQUAL(messages[0].message, "`b.car` doesn't fit: the source files add up to more than 4 GiB");
}
