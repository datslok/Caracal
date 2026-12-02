#include "test.h"

#include "compile_helpers.h"
#include "message_files.h"
#include "process_helpers.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

namespace {

PlacedMessage unknownPrnt(std::uint32_t line, std::uint32_t column) {
    return {.line = line, .column = column, .kind = "unknown-name", .text = "`prnt` isn't defined", .length = 4};
}

const std::string unknownPrntComment = "# message at 1: unknown-name: `prnt` isn't defined (4)\n";

// The repo, found from tests.exe's place in build/<preset>/, so no folder of this machine is built in.
std::filesystem::path repoFolder() {
    return testsProgramFolder().parent_path().parent_path();
}

std::filesystem::path messageTestFolder() {
    return repoFolder() / "tests" / "messages";
}

// Where a file's messages, as the compiler gives them now, are written when they differ, for
// tools/update_messages.py to copy over the file.
std::filesystem::path actualMessageFolder() {
    return testsProgramFolder() / "messages";
}

std::string readText(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// Sorted by path, so failures come in the same order every run (rule 9).
std::vector<std::filesystem::path> messageTestFiles() {
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(messageTestFolder())) {
        if (entry.is_regular_file() && entry.path().extension() == ".car") {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);
    return files;
}

std::vector<PlacedMessage> placedMessagesOf(const FrontEnd& front) {
    std::vector<PlacedMessage> messages;
    for (const diagnostics::Diagnostic& message : front.collector.sorted()) {
        const source::Location at = front.files.locate(message.span->start);
        messages.push_back({.line = at.line,
                            .column = at.column,
                            .kind = std::string(diagnostics::stableName(message.kind)),
                            .text = message.message,
                            .length = message.span->length});
    }
    return messages;
}

void checkMessageFile(const std::filesystem::path& path) {
    const std::filesystem::path relative = std::filesystem::relative(path, messageTestFolder());
    const std::string where = std::filesystem::relative(path, repoFolder()).generic_string();
    const std::string fileText = readText(path);
    auto front = runFrontEnd(withoutMessageComments(fileText));
    const std::vector<PlacedMessage> messages = placedMessagesOf(*front);
    const bool namedToFail = relative.filename().string().starts_with("fail_");
    if (namedToFail && messages.empty()) {
        test::recordFailure(where, 1, "named fail_ but gives no message");
    }
    if (!namedToFail && !messages.empty()) {
        test::recordFailure(where, 1, "gives messages but isn't named fail_");
    }
    const std::string actual = withMessageComments(withoutMessageComments(fileText), messages);
    if (actual == fileText) {
        return;
    }
    const std::filesystem::path actualPath = actualMessageFolder() / relative;
    std::filesystem::create_directories(actualPath.parent_path());
    std::ofstream(actualPath, std::ios::binary) << actual;
    test::recordFailure(where, 1,
                        "its messages differ from the compiler's, written to " +
                            std::filesystem::relative(actualPath, repoFolder()).generic_string() +
                            "; python tools/update_messages.py copies them over it");
}

std::vector<std::string_view> everyKind() {
    return {
#define CARACAL_DIAGNOSTIC(name, stableName, severity) stableName,
#include "diagnostics/kinds.def"
#undef CARACAL_DIAGNOSTIC
    };
}

} // namespace

TEST(aMessageGoesOnTheLineAboveItsLine) {
    CHECK_EQUAL(withMessageComments("x\nprnt(42)\n", {unknownPrnt(2, 1)}), "x\n" + unknownPrntComment + "prnt(42)\n");
}

TEST(theCommentGivesColumnKindTextAndLength) {
    const PlacedMessage message = {
        .line = 1, .column = 7, .kind = "number-too-large", .text = "too large", .length = 20};
    CHECK_EQUAL(withMessageComments("print(1)\n", {message}),
                "# message at 7: number-too-large: too large (20)\nprint(1)\n");
}

TEST(messagesOnOneLineKeepTheirOrder) {
    const std::string twoComments = unknownPrntComment + "# message at 6: unknown-name: `prnt` isn't defined (4)\n";
    CHECK_EQUAL(withMessageComments("prnt(prnt)\n", {unknownPrnt(1, 1), unknownPrnt(1, 6)}),
                twoComments + "prnt(prnt)\n");
}

TEST(aCommentIsIndentedAsItsLine) {
    CHECK_EQUAL(withMessageComments("    prnt\n", {unknownPrnt(1, 1)}), "    " + unknownPrntComment + "    prnt\n");
}

TEST(aMessagePastTheLastLineGoesAtTheEnd) {
    CHECK_EQUAL(withMessageComments("prnt\n", {unknownPrnt(2, 1)}), "prnt\n" + unknownPrntComment);
}

TEST(takingCommentsOutLeavesTheCode) {
    const std::string file = "# a comment of the test's own stays\n" + unknownPrntComment + "prnt(42)\n    " +
                             unknownPrntComment + "    x\n" + unknownPrntComment;
    CHECK_EQUAL(withoutMessageComments(file), "# a comment of the test's own stays\nprnt(42)\n    x\n");
}

TEST(theKindsOfAFilesMessagesAreFound) {
    const std::string file = unknownPrntComment + "# message at 7: number-too-large: too large (20)\nx\n";
    CHECK_EQUAL(messageKindsIn(file), (std::vector<std::string>{"unknown-name", "number-too-large"}));
}

// Every .car file under tests/messages gives exactly the messages written in it, no more and no fewer.
TEST(everyMessageTestFileMatchesTheCompiler) {
    REQUIRE(std::filesystem::is_directory(messageTestFolder()));
    std::filesystem::remove_all(actualMessageFolder());
    const std::vector<std::filesystem::path> files = messageTestFiles();
    REQUIRE(!files.empty());
    for (const std::filesystem::path& path : files) {
        checkMessageFile(path);
    }
}

// Carbon's coverage check: a kind of message no test produces fails here. The kinds about files on disk or linking
// can't come from a .car file's code; their tests are named beside them.
TEST(everyKindOfMessageHasAMessageTest) {
    const std::set<std::string_view> testedInCpp = {
        "cannot-read-file",  // source_test.cpp
        "source-too-large",  // source_test.cpp
        "cannot-write-file", // build_test.cpp
        "link-failed",       // build_test.cpp
    };
    std::set<std::string> found;
    for (const std::filesystem::path& path : messageTestFiles()) {
        for (std::string& kind : messageKindsIn(readText(path))) {
            found.insert(std::move(kind));
        }
    }
    for (std::string_view kind : everyKind()) {
        if (!testedInCpp.contains(kind) && !found.contains(std::string(kind))) {
            test::recordFailure(__FILE__, __LINE__, "no message test gives " + std::string(kind));
        }
    }
}
