#include "test.h"

#include "diagnostics/collector.h"
#include "diagnostics/print.h"
#include "source/source_files.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

// One file and the messages about it, printed as a run would print them.
struct Printed {
    source::SourceFiles files;
    diagnostics::Collector collector;
    source::FileId file;

    explicit Printed(std::string text) {
        file = *files.add("test.car", std::move(text), collector);
    }

    base::Span span(std::uint32_t offset, std::uint32_t length) const {
        return {.start = files.position(file, offset), .length = length};
    }

    std::string print(diagnostics::Options options = {}, bool colored = false) const {
        return diagnostics::printMessages(collector.sorted(), files, options, colored);
    }
};

diagnostics::Help didYouMeanPrint(const Printed& printed) {
    return {.text = "did you mean `print`? It's built in",
            .fix = diagnostics::Fix{.edits = {{.span = printed.span(0, 4), .text = "print"}}}};
}

const diagnostics::Options shortForm = {.format = diagnostics::MessageFormat::oneLine};

} // namespace

// Rust's shape (docs/design/errors.md): what's wrong, where, the line with the spot underlined, then the help with
// its fixed line, the change marked.
TEST(aMessageIsPrintedInRustsShape) {
    Printed printed("prnt(42)\n");
    printed.collector.report({.kind = diagnostics::Kind::unknownName,
                              .span = printed.span(0, 4),
                              .message = "`prnt` isn't defined",
                              .help = {didYouMeanPrint(printed)}});
    CHECK_EQUAL(printed.print(), std::string("error: `prnt` isn't defined\n") + " --> test.car:1:1\n" + "  |\n" +
                                     "1 | prnt(42)\n" + "  | ^^^^\n" + "  |\n" +
                                     "help: did you mean `print`? It's built in\n" + "  |\n" + "1 | print(42)\n" +
                                     "  | ~~~~~\n" + "lesson: caracal learn variables\n" + "\n" + "found 1 error\n");
}

// Each lesson once a run, under the first message it teaches about (docs/design/errors.md).
TEST(aLessonIsNamedOnceARun) {
    Printed printed("a\nb\nif c then d\n");
    for (const std::uint32_t offset : {0, 2}) {
        printed.collector.report(
            {.kind = diagnostics::Kind::unknownName, .span = printed.span(offset, 1), .message = "no such name"});
    }
    printed.collector.report({.kind = diagnostics::Kind::notABool, .span = printed.span(7, 1), .message = "no bool"});
    const std::string output = printed.print();
    const std::size_t first = output.find("  |\nlesson: caracal learn variables\n");
    CHECK(first < output.find("test.car:2:1"));
    CHECK_EQUAL(output.rfind("learn variables"), output.find("learn variables"));
    CHECK(output.contains("lesson: caracal learn choices\n"));
    CHECK(!printed.print(shortForm).contains("lesson"));
}

TEST(aHelpWithoutAFixIsOneLine) {
    Printed printed("x := 1\n\tprint(x)\n");
    printed.collector.report({.kind = diagnostics::Kind::tab,
                              .span = printed.span(7, 1),
                              .message = "tabs aren't allowed",
                              .help = {{.text = "use spaces"}}});
    const std::string output = printed.print();
    CHECK(output.find("  |\nhelp: use spaces\n\nfound 1 error\n") != std::string::npos);
}

// A tab is shown as four spaces, the width the lexer gives it, and the underline lines up with what is shown.
TEST(aTabIsShownAsFourSpaces) {
    Printed printed("if x then\n\tprnt(1)\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(11, 4), .message = "`prnt` isn't defined"});
    CHECK(printed.print().find("2 |     prnt(1)\n  |     ^^^^\n") != std::string::npos);
}

// Columns count characters: `θ` and `²` are two bytes each but one place on screen.
TEST(theUnderlineCountsCharactersNotBytes) {
    Printed printed("e := \U000003B8\U000000B2 + velocty\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(12, 7), .message = "`velocty` isn't defined"});
    const std::string output = printed.print();
    CHECK(output.find(" --> test.car:1:11\n") != std::string::npos);
    CHECK(output.find("1 | e := \U000003B8\U000000B2 + velocty\n  |           ^^^^^^^\n") != std::string::npos);
}

// Nothing to underline, as a forgotten `then` at a line's end: one mark where it goes.
TEST(anEmptySpanIsMarkedOnce) {
    Printed printed("if x > 0\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::expectedThen,
         .span = printed.span(8, 0),
         .message = "expected `then` at the end of the `if` line",
         .help = {{.text = "add `then`",
                   .fix = diagnostics::Fix{.sureness = diagnostics::Sureness::sure,
                                           .edits = {{.span = printed.span(8, 0), .text = " then"}}}}}});
    const std::string output = printed.print();
    CHECK(output.find("1 | if x > 0\n  |         ^\n") != std::string::npos);
    CHECK(output.find("1 | if x > 0 then\n  |         +++++\n") != std::string::npos);
}

// The gutter is as wide as the largest line number shown.
TEST(theGutterFitsTheLineNumber) {
    std::string text;
    for (int line = 1; line <= 9; ++line) {
        text += "x\n";
    }
    text += "prnt\n";
    Printed printed(text);
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(18, 4), .message = "`prnt` isn't defined"});
    CHECK(printed.print().find("  --> test.car:10:1\n   |\n10 | prnt\n   | ^^^^\n") != std::string::npos);
}

// A span over several lines (brackets join lines) shows each, underlined over its part.
TEST(aSpanOverTwoLinesShowsBoth) {
    Printed printed("x := (1 +\n    2)\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::mismatchedTypes, .span = printed.span(5, 11), .message = "two lines"});
    CHECK(printed.print().find("1 | x := (1 +\n  |      ^^^^\n2 |     2)\n  | ^^^^^^\n") != std::string::npos);
}

// Edits on one line are all shown in its fixed copy, each marked where it lands.
TEST(twoEditsOnALineAreMarkedWhereTheyLand) {
    Printed printed("a ** b ** c\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::wrongOperator,
         .span = printed.span(2, 2),
         .message = "powers",
         .help = {{.text = "write `^`",
                   .fix = diagnostics::Fix{.edits = {{.span = printed.span(2, 2), .text = "^"},
                                                     {.span = printed.span(7, 2), .text = "^"}}}}}});
    CHECK(printed.print().find("1 | a ^ b ^ c\n  |   ~   ~\n") != std::string::npos);
}

TEST(aWarningSaysSoAndIsCounted) {
    Printed printed("print(1.0 / 0.0)\n");
    printed.collector.report({.kind = diagnostics::Kind::decimalDivisionByZero,
                              .span = printed.span(12, 3),
                              .message = "dividing by a written 0.0 gives inf"});
    const std::string output = printed.print();
    CHECK(output.starts_with("warning: dividing by a written 0.0 gives inf\n"));
    CHECK(output.ends_with("\nfound 1 warning\n"));
}

TEST(aMessageAboutNoPlaceIsItsLineAlone) {
    Printed printed("");
    printed.collector.report({.kind = diagnostics::Kind::cannotReadFile, .message = "can't read `gone.car`"});
    CHECK_EQUAL(printed.print(), "error: can't read `gone.car`\n\nfound 1 error\n");
}

// A note shows its own place as the message shows its own, after the message's lines and before its help
// (docs/design/errors.md); the gutter fits the largest line of all.
TEST(aNoteShowsItsPlaceAfterTheMessageAndBeforeTheHelp) {
    std::string text = "double(x) := 2 * x\n";
    for (int line = 2; line <= 9; ++line) {
        text += "\n";
    }
    text += "print(double(1 < 2))\n";
    Printed printed(text);
    printed.collector.report(
        {.kind = diagnostics::Kind::mismatchedTypes,
         .span = printed.span(17, 1),
         .message = "`*` takes numbers, but this is true or false",
         .notes = {{.text = "x is true or false in this copy, made by the call", .span = printed.span(33, 13)}},
         .help = {{.text = "pass a number"}}});
    CHECK_EQUAL(printed.print(),
                std::string("error: `*` takes numbers, but this is true or false\n") + "  --> test.car:1:18\n" +
                    "   |\n" + " 1 | double(x) := 2 * x\n" + "   |                  ^\n" +
                    "note: x is true or false in this copy, made by the call\n" + "  --> test.car:10:7\n" + "   |\n" +
                    "10 | print(double(1 < 2))\n" + "   |       ^^^^^^^^^^^^^\n" + "   |\n" + "help: pass a number\n" +
                    "\n" + "found 1 error\n");
}

TEST(aNoteAboutNoPlaceIsItsLineAlone) {
    Printed printed("x\n");
    printed.collector.report({.kind = diagnostics::Kind::mismatchedTypes,
                              .span = printed.span(0, 1),
                              .message = "`x` isn't defined",
                              .notes = {{.text = "3 more calls between these"}}});
    CHECK(printed.print().find("  | ^\nnote: 3 more calls between these\n\nfound 1 error\n") != std::string::npos);
}

TEST(noMessagesPrintNothing) {
    Printed printed("print(1)\n");
    CHECK_EQUAL(printed.print(), "");
}

// After the limit's errors the rest are counted, not shown; warnings past it are cut too.
TEST(errorsPastTheLimitAreCountedNotShown) {
    Printed printed("a b c d\n");
    for (std::uint32_t offset = 0; offset < 8; offset += 2) {
        const diagnostics::Kind kind =
            offset == 4 ? diagnostics::Kind::decimalDivisionByZero : diagnostics::Kind::unknownName;
        printed.collector.report({.kind = kind, .span = printed.span(offset, 1), .message = std::to_string(offset)});
    }
    const std::string output = printed.print({.maxErrors = 2});
    CHECK(output.find("error: 2\n") != std::string::npos);
    CHECK(output.find("warning: 4\n") == std::string::npos);
    CHECK(output.find("error: 6\n") == std::string::npos);
    const std::string tooMany = "error: too many errors (2); fix these and run again, or raise --set maxErrors\n";
    const std::string count = "found 3 errors and 1 warning\n";
    CHECK(output.ends_with(tooMany + "\n" + count));
}

TEST(aLimitOfZeroShowsEveryError) {
    Printed printed("a b c\n");
    for (std::uint32_t offset = 0; offset < 6; offset += 2) {
        printed.collector.report(
            {.kind = diagnostics::Kind::unknownName, .span = printed.span(offset, 1), .message = "unknown"});
    }
    const std::string output = printed.print({.maxErrors = 0});
    CHECK(output.find("too many") == std::string::npos);
    CHECK(output.ends_with("found 3 errors\n"));
}

// The one-line form, for editors and tests: `file:line:column: severity: message`, no summary.
TEST(theOneLineFormIsOneLineAMessage) {
    Printed printed("x\nprnt(42)\n");
    printed.collector.report({.kind = diagnostics::Kind::unknownName,
                              .span = printed.span(2, 4),
                              .message = "`prnt` isn't defined",
                              .help = {{.text = "did you mean `print`?"}}});
    printed.collector.report({.kind = diagnostics::Kind::cannotReadFile, .message = "can't read `gone.car`"});
    CHECK_EQUAL(printed.print(shortForm), "error: can't read `gone.car`\ntest.car:2:1: error: `prnt` isn't defined\n");
}

// Each note a line of its own under its message, as GCC's: its place first when it has one.
TEST(theOneLineFormGivesEachNoteALine) {
    Printed printed("x\nf(x)\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName,
         .span = printed.span(0, 1),
         .message = "`x` isn't defined",
         .notes = {{.text = "made by the call", .span = printed.span(2, 4)}, {.text = "3 more calls between these"}}});
    const std::string expected = std::string("test.car:1:1: error: `x` isn't defined\n") +
                                 "test.car:2:1: note: made by the call\n" + "note: 3 more calls between these\n";
    CHECK_EQUAL(printed.print(shortForm), expected);
}

// The fixed line's marks are placed by screen width too: `θ` before the edit is two bytes but one place.
TEST(aFixAfterAGreekLetterIsMarkedUnderIt) {
    Printed printed("e := \U000003B8 + prnt\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName,
         .span = printed.span(10, 4),
         .message = "`prnt` isn't defined",
         .help = {{.text = "did you mean `print`?",
                   .fix = diagnostics::Fix{.edits = {{.span = printed.span(10, 4), .text = "print"}}}}}});
    CHECK(printed.print().find("1 | e := \U000003B8 + print\n  |          ~~~~~\n") != std::string::npos);
}

// A wide character, as Chinese text or an emoji, takes two places on screen, so the underline after it moves two.
TEST(theUnderlineSkipsTwoPlacesForAWideCharacter) {
    Printed printed("x := \U00004E2D + prnt\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(11, 4), .message = "`prnt` isn't defined"});
    const std::string output = printed.print();
    CHECK(output.find(" --> test.car:1:10\n") != std::string::npos);
    CHECK(output.find("1 | x := \U00004E2D + prnt\n  |           ^^^^\n") != std::string::npos);
}

TEST(anEmojiIsTwoPlacesWideUnderlined) {
    Printed printed("x := \U0001F600\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unexpectedCharacter, .span = printed.span(5, 4), .message = "unexpected"});
    CHECK(printed.print().find("1 | x := \U0001F600\n  |      ^^\n") != std::string::npos);
}

// A combining mark stacks on the letter before it and takes no place: `x̂` is one.
TEST(aCombiningMarkTakesNoPlace) {
    Printed printed("x\U00000302 + prnt\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(6, 4), .message = "`prnt` isn't defined"});
    CHECK(printed.print().find("1 | x\U00000302 + prnt\n  |     ^^^^\n") != std::string::npos);
}

namespace {

const diagnostics::Options jsonForm = {.format = diagnostics::MessageFormat::json};

} // namespace

// One JSON object a line, the summary last (the user's choice, docs/design/errors.md): columns from 1 and bytes from
// 0, each end just past the span, as rustc's.
TEST(theJsonFormIsAnObjectALineThenTheSummary) {
    Printed printed("prnt(42)\n");
    printed.collector.report({.kind = diagnostics::Kind::unknownName,
                              .span = printed.span(0, 4),
                              .message = "`prnt` isn't defined",
                              .help = {didYouMeanPrint(printed)}});
    const std::string span =
        R"({"file":"test.car","line":1,"column":1,"endLine":1,"endColumn":5,"byteStart":0,"byteEnd":4})";
    const std::string message = std::string(R"({"type":"message","kind":"unknown-name","severity":"error",)") +
                                R"("message":"`prnt` isn't defined","span":)" + span +
                                R"(,"notes":[],"help":[{"message":"did you mean `print`? It's built in","fix":)" +
                                R"({"sureness":"maybe","edits":[{"span":)" + span +
                                R"(,"text":"print"}]}}],"lesson":"variables"})";
    const std::string summary = R"({"type":"summary","errors":1,"warnings":0,"errorsShown":1})";
    CHECK_EQUAL(printed.print(jsonForm), message + "\n" + summary + "\n");
}

TEST(jsonGivesNoPlaceAsNullAndAHelpWithoutAFixAsNull) {
    Printed printed("");
    printed.collector.report({.kind = diagnostics::Kind::cannotReadFile,
                              .message = "can't read `gone.car`",
                              .help = {{.text = "check the name"}}});
    CHECK(printed.print(jsonForm).starts_with(
        R"({"type":"message","kind":"cannot-read-file","severity":"error","message":"can't read `gone.car`",)" +
        std::string(R"("span":null,"notes":[],"help":[{"message":"check the name","fix":null}],"lesson":null})") +
        "\n"));
}

// Each note its words and its place, or null for none, before the help.
TEST(jsonListsTheNotes) {
    Printed printed("x\nf(x)\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName,
         .span = printed.span(0, 1),
         .message = "`x` isn't defined",
         .notes = {{.text = "made by the call", .span = printed.span(2, 4)}, {.text = "3 more calls between these"}}});
    const std::string callSpan =
        R"({"file":"test.car","line":2,"column":1,"endLine":2,"endColumn":5,"byteStart":2,"byteEnd":6})";
    CHECK(printed.print(jsonForm).find(R"("notes":[{"message":"made by the call","span":)" + callSpan +
                                       R"(},{"message":"3 more calls between these","span":null}],"help":[])") !=
          std::string::npos);
}

// Columns count characters, bytes count bytes: `θ²` is two of one and four of the other.
TEST(jsonColumnsCountCharactersAndBytesCountBytes) {
    Printed printed("e := \U000003B8\U000000B2 + velocty\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(12, 7), .message = "`velocty` isn't defined"});
    CHECK(printed.print(jsonForm).find(
              R"("line":1,"column":11,"endLine":1,"endColumn":18,"byteStart":12,"byteEnd":19)") != std::string::npos);
}

// Quotes, backslashes and control characters are escaped; other characters stay as UTF-8, which JSON allows.
TEST(jsonEscapesWhatItMust) {
    Printed printed("x\n");
    printed.collector.report({.kind = diagnostics::Kind::unknownName,
                              .span = printed.span(0, 1),
                              .message = "a \"quote\", a \\, a tab\t, a line\n, a bell\a and \U000003B8"});
    CHECK(printed.print(jsonForm).find(R"("message":"a \"quote\", a \\, a tab\t, a line\n, a bell\u0007 and )" +
                                       std::string("\U000003B8\"")) != std::string::npos);
}

TEST(jsonFollowsTheLimitAndSaysHowManyItShowed) {
    Printed printed("a b c\n");
    for (std::uint32_t offset = 0; offset < 6; offset += 2) {
        printed.collector.report(
            {.kind = diagnostics::Kind::unknownName, .span = printed.span(offset, 1), .message = "unknown"});
    }
    const std::string output = printed.print({.format = diagnostics::MessageFormat::json, .maxErrors = 2});
    CHECK_EQUAL(static_cast<int>(std::ranges::count(output, '\n')), 3);
    CHECK(output.ends_with(R"({"type":"summary","errors":3,"warnings":0,"errorsShown":2})" + std::string("\n")));
}

TEST(jsonWithNoMessagesIsTheSummaryAlone) {
    Printed printed("print(1)\n");
    CHECK_EQUAL(printed.print(jsonForm),
                R"({"type":"summary","errors":0,"warnings":0,"errorsShown":0})" + std::string("\n"));
}

// A broken byte would make the line unreadable as JSON, so it becomes U+FFFD, the replacement character.
TEST(jsonReplacesABrokenByte) {
    Printed printed("x\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::invalidUtf8, .span = printed.span(0, 1), .message = std::string("bad \xFF byte")});
    CHECK(printed.print(jsonForm).find("\"message\":\"bad \U0000FFFD byte\"") != std::string::npos);
}

// Bytes count from the file's start, for tools that read the file as bytes; lines and columns are for people.
TEST(jsonBytesCountFromTheFilesStart) {
    Printed printed("x := 1\nprnt(x)\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(7, 4), .message = "`prnt` isn't defined"});
    CHECK(printed.print(jsonForm).find(R"("line":2,"column":1,"endLine":2,"endColumn":5,"byteStart":7,"byteEnd":11)") !=
          std::string::npos);
}

namespace {

// ANSI's codes, as Rust colours its messages: bold red errors, bold yellow warnings, a bold blue gutter.
const std::string red = "\x1b[1;31m";
const std::string yellow = "\x1b[1;33m";
const std::string blue = "\x1b[1;34m";
const std::string cyan = "\x1b[1;36m";
const std::string green = "\x1b[1;32m";
const std::string bold = "\x1b[1m";
const std::string reset = "\x1b[0m";

} // namespace

TEST(colourPaintsEachPartOfAMessage) {
    Printed printed("prnt(42)\n");
    printed.collector.report({.kind = diagnostics::Kind::unknownName,
                              .span = printed.span(0, 4),
                              .message = "`prnt` isn't defined",
                              .help = {didYouMeanPrint(printed)}});
    const std::string expected = red + "error" + reset + bold + ": `prnt` isn't defined" + reset + "\n" + blue +
                                 " -->" + reset + " test.car:1:1\n" + blue + "  |" + reset + "\n" + blue + "1 |" +
                                 reset + " prnt(42)\n" + blue + "  |" + reset + " " + red + "^^^^" + reset + "\n" +
                                 blue + "  |" + reset + "\n" + cyan + "help" + reset +
                                 ": did you mean `print`? It's built in\n" + blue + "  |" + reset + "\n" + blue +
                                 "1 |" + reset + " print(42)\n" + blue + "  |" + reset + " " + green + "~~~~~" + reset +
                                 "\n" + cyan + "lesson" + reset + ": caracal learn variables\n\nfound 1 error\n";
    CHECK_EQUAL(printed.print({}, true), expected);
}

TEST(aWarningIsPaintedYellow) {
    Printed printed("print(1.0 / 0.0)\n");
    printed.collector.report({.kind = diagnostics::Kind::decimalDivisionByZero,
                              .span = printed.span(12, 3),
                              .message = "dividing by a written 0.0 gives inf"});
    const std::string output = printed.print({}, true);
    CHECK(output.starts_with(yellow + "warning" + reset));
    CHECK(output.find(yellow + "^^^" + reset) != std::string::npos);
}

TEST(theOneLineFormPaintsOnlyTheSeverity) {
    Printed printed("prnt\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(0, 4), .message = "`prnt` isn't defined"});
    CHECK_EQUAL(printed.print(shortForm, true), "test.car:1:1: " + red + "error" + reset + ": `prnt` isn't defined\n");
}

TEST(theTooManyLineIsPaintedAsAnError) {
    Printed printed("a b\n");
    for (std::uint32_t offset = 0; offset < 4; offset += 2) {
        printed.collector.report(
            {.kind = diagnostics::Kind::unknownName, .span = printed.span(offset, 1), .message = "unknown"});
    }
    CHECK(printed.print({.maxErrors = 1}, true).find(red + "error" + reset + ": too many errors (1)") !=
          std::string::npos);
}

// The JSON form is read by tools, never a terminal: no colour, whatever the caller says (docs/design/errors.md).
TEST(jsonIsNeverPainted) {
    Printed printed("prnt\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(0, 4), .message = "`prnt` isn't defined"});
    CHECK_EQUAL(printed.print(jsonForm, true), printed.print(jsonForm, false));
}

// `note` and its underline bold green, as Rust paints a note's label (from memory); its place's gutter blue.
TEST(aNoteIsPaintedGreen) {
    Printed printed("x\nf(x)\n");
    printed.collector.report({.kind = diagnostics::Kind::unknownName,
                              .span = printed.span(0, 1),
                              .message = "`x` isn't defined",
                              .notes = {{.text = "made by the call", .span = printed.span(2, 4)}}});
    const std::string note = green + "note" + reset + ": made by the call\n" + blue + " -->" + reset +
                             " test.car:2:1\n" + blue + "  |" + reset + "\n" + blue + "2 |" + reset + " f(x)\n" + blue +
                             "  |" + reset + " " + green + "^^^^" + reset + "\n";
    CHECK(printed.print({}, true).find(note) != std::string::npos);
}

TEST(withoutColourThereIsNoEscape) {
    Printed printed("prnt\n");
    printed.collector.report(
        {.kind = diagnostics::Kind::unknownName, .span = printed.span(0, 4), .message = "`prnt` isn't defined"});
    CHECK(printed.print().find('\x1b') == std::string::npos);
}
