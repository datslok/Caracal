#include "test.h"

#include "diagnostics/kind.h"
#include "driver/learn.h"
#include "driver/run.h"
#include "driver/write_text.h"
#include "process_helpers.h"

#include <windows.h>

#include <algorithm>
#include <string>
#include <vector>

// `caracal learn` (docs/design/lessons.md): the lessons inside caracal, shown in the terminal, and the lesson each kind
// of message names.

namespace {

constexpr diagnostics::Kind everyKind[] = {
#define CARACAL_DIAGNOSTIC(name, stableName, severity, lesson) diagnostics::Kind::name,
#include "diagnostics/kinds.def"
#undef CARACAL_DIAGNOSTIC
};

driver::RunResult learn(std::vector<std::string_view> words) {
    words.insert(words.begin(), "learn");
    return driver::runCaracal(words);
}

} // namespace

// A new lesson is listed in src/driver/CMakeLists.txt, or this fails.
TEST(learnHoldsEveryLessonAsItIsWritten) {
    const std::vector<std::filesystem::path> files = sortedFiles(repoFolder() / "docs" / "learn", ".md");
    REQUIRE_EQUAL(driver::lessons().size(), files.size());
    for (std::size_t index = 0; index < files.size(); ++index) {
        // 06-loops.md is the lesson loops.
        CHECK_EQUAL(driver::lessons()[index].name, files[index].stem().string().substr(3));
        CHECK_EQUAL(driver::lessons()[index].markdown, bytesOf(files[index]));
    }
}

TEST(learnKnowsEveryLessonAMessageNames) {
    for (const diagnostics::Kind kind : everyKind) {
        const std::string_view lesson = diagnostics::lesson(kind);
        if (!lesson.empty()) {
            CHECK(std::ranges::contains(driver::lessons(), lesson, &driver::Lesson::name));
        }
    }
}

TEST(mistakesOnlyListsHaveNameTheirLesson) {
    CHECK_EQUAL(diagnostics::lesson(diagnostics::Kind::listTypeUnknown), "lists");
    CHECK_EQUAL(diagnostics::lesson(diagnostics::Kind::resizedInLoop), "lists");
}

TEST(mistakesACopyMendsNameTheLessonOnCopies) {
    CHECK_EQUAL(diagnostics::lesson(diagnostics::Kind::lookedInto), "copies");
    CHECK_EQUAL(diagnostics::lesson(diagnostics::Kind::usedAfterMove), "copies");
}

TEST(mistakesOnlySlicesHaveNameTheirLesson) {
    CHECK_EQUAL(diagnostics::lesson(diagnostics::Kind::sliceCantResize), "slices");
    CHECK_EQUAL(diagnostics::lesson(diagnostics::Kind::sliceLengthMismatch), "slices");
}

TEST(aTupleWithoutBracketsNamesTheLessonOnTuples) {
    CHECK_EQUAL(diagnostics::lesson(diagnostics::Kind::tupleNeedsBrackets), "tuples");
}

TEST(learnAloneListsTheLessons) {
    const driver::RunResult result = learn({});
    CHECK_EQUAL(result.exitCode, 0);
    CHECK(result.output.contains("  caracal learn first-program        Your first program\n"));
    CHECK(result.output.contains("  caracal learn loops                Loops\n"));
}

TEST(learnShowsALesson) {
    const driver::RunResult result = learn({"loops"});
    CHECK_EQUAL(result.exitCode, 0);
    CHECK(result.output.starts_with("Loops\n=====\n\nA loop does something many times"));
    CHECK(result.output.ends_with("Next: caracal learn errors\n"));
}

TEST(learnHasNoLessonOfAnotherName) {
    const driver::RunResult result = learn({"lops"});
    CHECK_EQUAL(result.exitCode, 1);
    CHECK_EQUAL(result.errors, "caracal: no lesson 'lops': caracal learn lists them\n");
    CHECK_EQUAL(learn({"loops", "maths"}).errors, "caracal: one lesson at a time: loops, then maths\n");
}

// Markdown's marks for a web page go, code stands out by its indent, and lines break between words.
TEST(learnTurnsAPageIntoTerminalText) {
    const std::string page =
        textLines({"# Loops",
                   "",
                   "## `for`: a \U0000221E loop",
                   "",
                   "One **bold** word, then `a ** b` as it is.",
                   "",
                   "```car file=a.car",
                   "for i in 1 .. 5 do",
                   "    print(i) # **",
                   "```",
                   "",
                   "```output",
                   "1",
                   "```",
                   "",
                   "```error",
                   "error: no",
                   "```",
                   "",
                   "- **A list's line** that is far too long for a terminal eighty characters wide goes on below.",
                   "",
                   "**Next:** [Reading an error](07-errors.md)"});
    CHECK_EQUAL(driver::terminalText(page),
                textLines({"Loops",
                           "=====",
                           "",
                           "`for`: a \U0000221E loop",
                           "---------------",
                           "",
                           "One bold word, then `a ** b` as it is.",
                           "",
                           "    for i in 1 .. 5 do",
                           "        print(i) # **",
                           "",
                           "It prints:",
                           "",
                           "    1",
                           "",
                           "Caracal says:",
                           "",
                           "    error: no",
                           "",
                           "- A list's line that is far too long for a terminal eighty characters wide goes",
                           "  on below.",
                           "",
                           "Next: caracal learn errors"}));
}

// A console is given characters, never bytes its old code page would read as others; an emoji is two UTF-16 halves.
TEST(learnWritesGreekToAConsole) {
    HANDLE screen = CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                              CONSOLE_TEXTMODE_BUFFER, nullptr);
    REQUIRE(screen != INVALID_HANDLE_VALUE);
    driver::writeText(screen, "\U000003B8 := \U0000221A(2)");
    std::wstring shown(9, L' ');
    DWORD read = 0;
    ReadConsoleOutputCharacterW(screen, shown.data(), static_cast<DWORD>(shown.size()), {.X = 0, .Y = 0}, &read);
    CloseHandle(screen);
    CHECK(shown == L"\U000003B8 := \U0000221A(2)");
}

TEST(learnWritesBytesToAFile) {
    const std::filesystem::path path = freshFolder("write_text") / "text.txt";
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    driver::writeText(file, "\U000003B8\n");
    CloseHandle(file);
    CHECK_EQUAL(bytesOf(path), "\U000003B8\n");
}
