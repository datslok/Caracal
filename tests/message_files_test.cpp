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

std::filesystem::path messageTestFolder() {
    return repoFolder() / "tests" / "messages";
}

// Where a file's messages, as the compiler gives them now, are written when they differ, for
// tools/update_messages.py to copy over the file.
std::filesystem::path actualMessageFolder() {
    return testsProgramFolder() / "messages";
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

std::optional<PlacedFix> placedFixOf(const FrontEnd& front, const std::optional<diagnostics::Fix>& fix) {
    if (!fix) {
        return std::nullopt;
    }
    PlacedFix placed = {.sureness = fix->sureness == diagnostics::Sureness::sure ? "sure" : "maybe"};
    for (const diagnostics::Edit& edit : fix->edits) {
        const source::Location at = front.files.locate(edit.span.start);
        placed.edits.push_back({.line = at.line, .column = at.column, .length = edit.span.length, .text = edit.text});
    }
    return placed;
}

std::vector<PlacedMessage> placedMessagesOf(const FrontEnd& front) {
    std::vector<PlacedMessage> messages;
    for (const diagnostics::Diagnostic& message : front.collector.sorted()) {
        const source::Location at = front.files.locate(message.span->start);
        PlacedMessage placed = {.line = at.line,
                                .column = at.column,
                                .kind = std::string(diagnostics::stableName(message.kind)),
                                .text = message.message,
                                .length = message.span->length};
        for (const diagnostics::Note& note : message.notes) {
            std::optional<PlacedSpan> place;
            if (note.span) {
                const source::Location noteAt = front.files.locate(note.span->start);
                place = PlacedSpan{.line = noteAt.line, .column = noteAt.column, .length = note.span->length};
            }
            placed.notes.push_back({.text = note.text, .place = place});
        }
        for (const diagnostics::Help& help : message.help) {
            placed.help.push_back({.text = help.text, .fix = placedFixOf(front, help.fix)});
        }
        messages.push_back(std::move(placed));
    }
    return messages;
}

void checkMessageFile(const std::filesystem::path& path) {
    const std::filesystem::path relative = std::filesystem::relative(path, messageTestFolder());
    const std::string where = std::filesystem::relative(path, repoFolder()).generic_string();
    const std::string fileText = bytesOf(path);
    // A layer's files see only the messages of that layer and those below it.
    const Through through = relative.begin()->string() == "check" ? Through::check : Through::parse;
    auto front = runFrontEnd(withoutMessageComments(fileText), through);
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
#define CARACAL_DIAGNOSTIC(name, stableName, severity, lesson) stableName,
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
        .line = 1, .column = 7, .kind = "number-doesnt-fit", .text = "too large", .length = 20};
    CHECK_EQUAL(withMessageComments("print(1)\n", {message}),
                "# message at 7: number-doesnt-fit: too large (20)\nprint(1)\n");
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

TEST(helpLinesAndFixesGoUnderTheirMessage) {
    PlacedMessage message = unknownPrnt(1, 1);
    message.help = {
        {.text = "did you mean `print`? It's built in",
         .fix = PlacedFix{.sureness = "maybe", .edits = {{.line = 1, .column = 1, .length = 4, .text = "print"}}}},
        {.text = "no fix here"}};
    CHECK_EQUAL(withMessageComments("prnt(1)\n", {message}),
                unknownPrntComment + "# help: did you mean `print`? It's built in\n" +
                    "# fix maybe: 1 (4) \"print\"\n# help: no fix here\nprnt(1)\n");
}

// A fix's text is quoted, so an insertion of a quote, a backslash or a line end reads back unambiguously. An edit
// on another line than its message's names the line, counted in the code without the comments.
TEST(aFixWithSeveralEditsQuotesEachText) {
    PlacedMessage message = unknownPrnt(1, 1);
    const std::vector<PlacedEdit> edits = {{.line = 1, .column = 1, .length = 0, .text = "(\"\\\n"},
                                           {.line = 2, .column = 3, .length = 1, .text = ""}};
    message.help = {{.text = "wrap it", .fix = PlacedFix{.sureness = "sure", .edits = edits}}};
    CHECK_EQUAL(withMessageComments("prnt\n", {message}),
                unknownPrntComment + "# help: wrap it\n# fix sure: 1 (0) \"(\\\"\\\\\\n\", 2:3 (1) \"\"\nprnt\n");
}

TEST(takingCommentsOutTakesHelpAndFixLinesToo) {
    const std::string file = unknownPrntComment + "# help: did you mean `print`?\n# fix maybe: 1:1 (4) \"print\"\n" +
                             "prnt(1)\n# help: a comment of the test's own, under no message, stays\n";
    CHECK_EQUAL(withoutMessageComments(file),
                "prnt(1)\n# help: a comment of the test's own, under no message, stays\n");
}

// Notes go between the message and its help, as printed: a note's place as a fix's edit gives it, the line only when
// it isn't the message's; a note about no place is its words alone.
TEST(notesGoUnderTheirMessageBeforeTheHelp) {
    PlacedMessage message = unknownPrnt(1, 1);
    message.notes = {{.text = "made here", .place = PlacedSpan{.line = 2, .column = 3, .length = 5}},
                     {.text = "and here", .place = PlacedSpan{.line = 1, .column = 6, .length = 1}},
                     {.text = "3 more calls between these"}};
    message.help = {{.text = "no fix here"}};
    CHECK_EQUAL(withMessageComments("prnt(1)\nx\n", {message}),
                unknownPrntComment + "# note at 2:3: made here (5)\n# note at 6: and here (1)\n" +
                    "# note: 3 more calls between these\n# help: no fix here\nprnt(1)\nx\n");
}

TEST(takingCommentsOutTakesNoteLinesToo) {
    const std::string file = unknownPrntComment + "# note at 2:3: made here (5)\n# note: more\nprnt(1)\n" +
                             "# note: a comment of the test's own, under no message, stays\n";
    CHECK_EQUAL(withoutMessageComments(file),
                "prnt(1)\n# note: a comment of the test's own, under no message, stays\n");
}

TEST(theKindsOfAFilesMessagesAreFound) {
    const std::string file = unknownPrntComment + "# message at 7: number-doesnt-fit: too large (20)\nx\n";
    CHECK_EQUAL(messageKindsIn(file), (std::vector<std::string>{"unknown-name", "number-doesnt-fit"}));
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

namespace {

// The code with a fix's edits made, the last first so earlier offsets stay right.
std::string withFixApplied(const FrontEnd& front, const diagnostics::Fix& fix) {
    std::string code(front.files.text(front.file));
    std::vector<diagnostics::Edit> edits = fix.edits;
    std::ranges::sort(edits, [](const auto& left, const auto& right) { return left.span.start > right.span.start; });
    const std::uint32_t fileStart = front.files.position(front.file, 0).value;
    for (const diagnostics::Edit& edit : edits) {
        code.replace(edit.span.start.value - fileStart, edit.span.length, edit.text);
    }
    return code;
}

} // namespace

// A `sure` fix is what the compiler itself went on as if written (docs/design/errors.md, Clang's rule), so making
// it takes away its own message and brings no new one.
TEST(everySureFixTakesAwayItsMessageAndBringsNoOther) {
    for (const std::filesystem::path& path : messageTestFiles()) {
        const std::filesystem::path relative = std::filesystem::relative(path, messageTestFolder());
        const Through through = relative.begin()->string() == "check" ? Through::check : Through::parse;
        const auto front = runFrontEnd(withoutMessageComments(bytesOf(path)), through);
        const std::size_t before = front->collector.sorted().size();
        for (const diagnostics::Diagnostic& message : front->collector.sorted()) {
            for (const diagnostics::Help& help : message.help) {
                if (!help.fix || help.fix->sureness != diagnostics::Sureness::sure) {
                    continue;
                }
                const auto fixed = runFrontEnd(withFixApplied(*front, *help.fix), through);
                const std::size_t after = fixed->collector.sorted().size();
                if (after != before - 1) {
                    test::recordFailure(relative.generic_string(), front->files.locate(message.span->start).line,
                                        std::format("its sure fix \"{}\" leaves {} messages of {}, not one fewer",
                                                    help.fix->edits.front().text, after, before));
                }
            }
        }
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
        "lone-cr",           // lex_test.cpp: an editor may turn it into a line end
        "invalid-utf8",      // lex_test.cpp: a file of broken bytes is easily mangled
    };
    std::set<std::string> found;
    for (const std::filesystem::path& path : messageTestFiles()) {
        for (std::string& kind : messageKindsIn(bytesOf(path))) {
            found.insert(std::move(kind));
        }
    }
    for (std::string_view kind : everyKind()) {
        if (!testedInCpp.contains(kind) && !found.contains(std::string(kind))) {
            test::recordFailure(__FILE__, __LINE__, "no message test gives " + std::string(kind));
        }
    }
}
