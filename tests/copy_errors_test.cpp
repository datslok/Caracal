// A mistake inside a copy: the failing line, a note for each call that made the copy, alike copies merged
// (docs/design/functions.md).

#include "test.h"

#include "compile_helpers.h"

#include <format>
#include <string>
#include <vector>

namespace {

// A note as a test reads it: its words, and its place as line, column and length, or nothing.
struct SeenNote {
    std::string text;
    std::string place;

    bool operator==(const SeenNote&) const = default;
};

std::vector<SeenNote> notesOf(const FrontEnd& front, const diagnostics::Diagnostic& message) {
    std::vector<SeenNote> notes;
    for (const diagnostics::Note& note : message.notes) {
        std::string place;
        if (note.span) {
            const source::Location at = front.files.locate(note.span->start);
            place = std::format("{}:{} ({})", at.line, at.column, note.span->length);
        }
        notes.push_back({.text = note.text, .place = place});
    }
    return notes;
}

std::string shown(const std::vector<SeenNote>& notes) {
    std::string text;
    for (const SeenNote& note : notes) {
        text += std::format("[{} | {}] ", note.text, note.place);
    }
    return text;
}

} // namespace

TEST(anErrorInACopyNamesTheCallThatMadeIt) {
    auto front = runFrontEnd("double(x) := 2 * x\nprint(double(1 < 2))\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(messages[0].message, "`*` takes numbers, but this is a bool");
    CHECK_EQUAL(shown(notesOf(*front, messages[0])),
                shown({{.text = "x is a bool in this copy, made by the call", .place = "2:7 (13)"}}));
}

// A copy made inside another copy names that copy's call too, nearest first, out to the script.
TEST(aChainOfCopiesNamesEveryCall) {
    auto front = runFrontEnd("double(x) := 2 * x\nquadruple(y) := double(double(y))\nprint(quadruple(1 < 2))\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(shown(notesOf(*front, messages[0])),
                shown({{.text = "x is a bool in this copy, made by the call", .place = "2:24 (9)"},
                       {.text = "y is a bool in this copy of `quadruple`, made by the call", .place = "3:7 (16)"}}));
}

// The same words at the same place, from two copies, are one message naming both calls; its error counted once.
TEST(copiesFailingAlikeGiveOneMessage) {
    auto front = runFrontEnd("f(x) :=\n    n: u8 = 300\n    return x\nprint(f(1))\nprint(f(2.5))\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(front->collector.errorCount(), 1);
    CHECK_EQUAL(shown(notesOf(*front, messages[0])),
                shown({{.text = "x is an i64 in this copy, made by the call", .place = "4:7 (4)"},
                       {.text = "x is an f64 in this copy, made by the call", .place = "5:7 (6)"}}));
}

// Different words at the same place stay two messages, each naming its own call.
TEST(copiesFailingInDifferentWordsStaySeparate) {
    auto front = runFrontEnd("double(x) := 2 * x\nprint(double(1 < 2))\nr := double(1 .. 2)\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 2);
    CHECK_EQUAL(messages[0].message, "`*` takes numbers, but this is a bool");
    CHECK_EQUAL(shown(notesOf(*front, messages[0])),
                shown({{.text = "x is a bool in this copy, made by the call", .place = "2:7 (13)"}}));
    CHECK_EQUAL(messages[1].message, "`*` takes numbers, but this is an Interval[i64]");
    CHECK_EQUAL(shown(notesOf(*front, messages[1])),
                shown({{.text = "x is an Interval[i64] in this copy, made by the call", .place = "3:6 (14)"}}));
}

// Only the parameters whose type was left out are named: a written type is the same in every copy.
TEST(aNoteNamesEachUntypedParameter) {
    auto front = runFrontEnd("pick(a, scale: f64, b) := b * scale\nprint(pick(1, 2.0, 1 < 2))\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(shown(notesOf(*front, messages[0])),
                shown({{.text = "a is an i64 and b is a bool in this copy, made by the call", .place = "2:7 (19)"}}));
}

// A mistake in a function with every type written is no copy's: no note.
TEST(aFunctionWithEveryTypeWrittenGetsNoNote) {
    auto front = runFrontEnd("f(x: i64) :=\n    n: u8 = 300\n    return x\nprint(f(1))\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK(messages[0].notes.empty());
}

namespace {

// f1 calls f2 ... calls f12, which fails: a chain of 12 calls, f1's from the script on the last line.
std::string chainOfTwelve() {
    std::string text;
    for (int index = 1; index < 12; ++index) {
        text += std::format("f{}(x) := f{}(x)\n", index, index + 1);
    }
    return text + "f12(x) := 2 * x\nprint(f1(1 < 2))\n";
}

} // namespace

// Past the limit of 10 calls, the 5 nearest and the 5 furthest, a note between them counting the rest, as Clang's.
TEST(aLongChainShowsItsNearestAndFurthestCalls) {
    auto front = runFrontEnd(chainOfTwelve());
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    const std::vector<SeenNote> notes = notesOf(*front, messages[0]);
    REQUIRE_EQUAL(notes.size(), 11);
    CHECK_EQUAL(notes[0].text, "x is a bool in this copy, made by the call");
    CHECK_EQUAL(notes[0].place, "11:11 (6)");
    CHECK_EQUAL(notes[4].text, "x is a bool in this copy of `f8`, made by the call");
    CHECK_EQUAL(notes[5].text, "2 more calls between these; `--set maxCallNotes=0` shows every one");
    CHECK_EQUAL(notes[5].place, "");
    CHECK_EQUAL(notes[6].text, "x is a bool in this copy of `f5`, made by the call");
    CHECK_EQUAL(notes[10].text, "x is a bool in this copy of `f1`, made by the call");
    CHECK_EQUAL(notes[10].place, "13:7 (9)");
}

TEST(aLimitOfZeroShowsEveryCall) {
    auto front = runFrontEnd(chainOfTwelve(), Through::check, {}, {.maxCallNotes = 0});
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(messages[0].notes.size(), 12);
}

// "Always true" depends on the type, so inside copies it warns only when every copy warns (docs/design/comparisons.md):
// `health >= 0` is always true for a u8 but a real test for an i64.
TEST(aWarningInOneCopyOnlyIsQuiet) {
    auto front = runFrontEnd(R"(isAlive(health) := health >= 0
small: u8 = 3
a := isAlive(small)
b := isAlive(-5)
)");
    CHECK(front->collector.empty());
}

// Every copy warning: each warning goes out, with its call; different words stay separate messages.
TEST(aWarningInEveryCopyGoesOutWithItsCalls) {
    auto front = runFrontEnd(R"(isAlive(health) := health >= 0
small: u8 = 3
tiny: u16 = 4
a := isAlive(small)
b := isAlive(tiny)
)");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 2);
    CHECK_EQUAL(messages[0].message, "always true: a u8 is at least 0");
    CHECK_EQUAL(shown(notesOf(*front, messages[0])),
                shown({{.text = "health is a u8 in this copy, made by the call", .place = "4:6 (14)"}}));
    CHECK_EQUAL(messages[1].message, "always true: a u16 is at least 0");
    CHECK_EQUAL(shown(notesOf(*front, messages[1])),
                shown({{.text = "health is a u16 in this copy, made by the call", .place = "5:6 (13)"}}));
}

// A copy asking for ever bigger copies of itself stops at 128 deep (the user's rule, docs/design/functions.md), at the
// growing call, its notes the usual ten, each type past 3 deep cut to `…`.
TEST(copiesAskingForBiggerCopiesStopAt128Deep) {
    auto front = runFrontEnd("grow(x) := grow((x, x))\ngrow(1)\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(diagnostics::stableName(messages[0].kind), "copies-too-deep");
    CHECK_EQUAL(messages[0].message, "`grow` keeps asking for a bigger copy of itself: 128 deep");
    const source::Location at = front->files.locate(messages[0].span->start);
    CHECK_EQUAL(std::format("{}:{} ({})", at.line, at.column, messages[0].span->length), "1:12 (12)");
    const std::vector<SeenNote> notes = notesOf(*front, messages[0]);
    REQUIRE_EQUAL(notes.size(), 11);
    CHECK_EQUAL(notes[0].text, "x is a tuple (((…, …), (…, …)), ((…, …), (…, …))) in this copy, made by the call");
    CHECK_EQUAL(notes[5].text, "118 more calls between these; `--set maxCallNotes=0` shows every one");
    CHECK_EQUAL(notes[8].text, "x is a tuple ((i64, i64), (i64, i64)) in this copy of `grow`, made by the call");
    CHECK_EQUAL(notes[10].text, "x is an i64 in this copy of `grow`, made by the call");
    CHECK_EQUAL(notes[10].place, "2:1 (7)");
}

// The depth counts copies of one function: a chain through other functions grows as far as they go, and a growing
// pair stops alike, the function told the one whose copies ran out. Both limits are settings.
TEST(theCopyDepthCountsCopiesOfOneFunction) {
    auto chain = runFrontEnd(chainOfTwelve(), Through::check, {}, {.maxCopyDepth = 2});
    REQUIRE_EQUAL(chain->collector.sorted().size(), 1);
    CHECK_EQUAL(chain->collector.sorted()[0].message, "`*` takes numbers, but this is a bool");
    auto pair = runFrontEnd("ping(x) := pong((x, 1))\npong(x) := ping((x, 2))\nping(0)\n", Through::check, {},
                            {.maxCallNotes = 0, .maxCopyDepth = 3, .maxTypeDepth = 2});
    const std::vector<diagnostics::Diagnostic> messages = pair->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(messages[0].message, "`ping` keeps asking for a bigger copy of itself: 3 deep");
    REQUIRE_EQUAL(messages[0].notes.size(), 6);
    CHECK_EQUAL(messages[0].notes[0].text, "x is a tuple ((…, i64), i64) in this copy, made by the call");
}

// A mistake in a copy made by a call inside a function checked where it is written is told: before, it was taken as
// covered by its own message, so it and the program's line calling it went silent.
TEST(aMistakeInACopyMadeWhereWrittenIsTold) {
    auto front = runFrontEnd(R"(Shows := interface
    show(self) -> i64

Box := struct
    v: i64
    show(self) := self.v

helper(s: Shows, x) := x + true
outer(s: Shows) := helper(s, 1)
print(outer(Box(1)))
)");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(front->files.locate(messages[0].span->start).line, 8);
}

// An interface's fit needing a copy past the limit, as a method's body grows a struct each time, is a misfit saying
// so, as a function value's is: no copy is made for it. The method's growth is told where it is written, which covers
// the program's copies.
TEST(aFitNeedingACopyTooDeepSaysSo) {
    auto front = runFrontEnd(R"(Steps := interface
    step(self, x: i64) -> i64

Box[T] := struct
    v: T

    step(self, x) := Box((self.v, 1)).step(x) + ask(self)

ask(s: Steps) := s.step(1)

print(Box(1).step(true))
)",
                             Through::check, {}, {.maxCallNotes = 0, .maxCopyDepth = 3});
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(messages[0].message, "`step` keeps asking for a bigger copy of itself: 3 deep");
}

// A function with every type written has one copy, so it warns as any line does.
TEST(aWarningInAFunctionWithEveryTypeWrittenStays) {
    auto front = runFrontEnd("isAlive(health: u8) := health >= 0\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(messages[0].message, "always true: a u8 is at least 0");
    CHECK(messages[0].notes.empty());
}

// An unnamed function with no inputs is a link in the chain of calls, though it has no note of its own: the depth is
// counted through it.
TEST(theCopyDepthCountsThroughAnUnnamedFunctionWithNoInputs) {
    auto front = runFrontEnd("grow(x) := (() => grow((x, 1)))()\ngrow(1)\n", Through::check, {},
                             {.maxCallNotes = 0, .maxCopyDepth = 3});
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(messages[0].message, "`grow` keeps asking for a bigger copy of itself: 3 deep");
    CHECK_EQUAL(messages[0].notes.size(), 3);
}

// A function value a generic function gave back, its `T` made bigger each time, counts as one function.
TEST(theCopyDepthCountsFunctionsAGenericOneGaveBack) {
    auto front = runFrontEnd("box[T](k: T) := () => box((k, k))()\nuse1[S](k: S) := box(k)()\n", Through::check, {},
                             {.maxCopyDepth = 3});
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(diagnostics::stableName(messages[0].kind), "copies-too-deep");
}

TEST(aMistakeInAnUnnamedFunctionWithNoInputsNamesTheCallsToIt) {
    auto front = runFrontEnd("add(x) := (() => x + (1 < 2))()\nadd(1)\n");
    const std::vector<diagnostics::Diagnostic> messages = front->collector.sorted();
    REQUIRE_EQUAL(messages.size(), 1);
    CHECK_EQUAL(shown(notesOf(*front, messages[0])),
                shown({{.text = "x is an i64 in this copy of `add`, made by the call", .place = "2:1 (6)"}}));
}
