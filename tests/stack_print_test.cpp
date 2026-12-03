#include "test.h"

#include "process_helpers.h"

#include "runtime/stack_table.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// A run-time error's call stack as the program prints it (docs/design/errors.md), from a hand-made table and a
// made-up stack walked by stand-ins for Windows' calls.

namespace {

constexpr unsigned long long imageBase = 0x140000000;
// An address outside the program, as Windows' own frames are.
constexpr unsigned long long outsideTheProgram = 0x7FF800000000;

// The made-up stack: the capturing function's own address first, then the return addresses, innermost first. The
// stack pointer says how far a walk has come, 16 bytes a frame from stackStart, as a real context carries its place.
std::vector<unsigned long long> stack;
constexpr unsigned long long stackStart = 0x1000;
std::string written;
char functionEntry = 0;

void setInstructionPointer(void* context, unsigned long long address) {
    __builtin_memcpy(static_cast<unsigned char*>(context) + runtime::contextInstructionPointer, &address,
                     sizeof(address));
}

void captureContext(void* context) {
    setInstructionPointer(context, stack.empty() ? 0 : stack[0]);
    const unsigned long long stackPointer = stackStart;
    __builtin_memcpy(static_cast<unsigned char*>(context) + runtime::contextStackPointer, &stackPointer,
                     sizeof(stackPointer));
}

void* lookupFunctionEntry(unsigned long long, unsigned long long* base, void*) {
    *base = imageBase;
    return &functionEntry;
}

void* virtualUnwind(unsigned int, unsigned long long, unsigned long long, void*, void* context, void**,
                    unsigned long long*, void*) {
    unsigned long long stackPointer = 0;
    unsigned char* bytes = static_cast<unsigned char*>(context) + runtime::contextStackPointer;
    __builtin_memcpy(&stackPointer, bytes, sizeof(stackPointer));
    const std::size_t next = (stackPointer - stackStart) / 16 + 1;
    setInstructionPointer(context, next < stack.size() ? stack[next] : 0);
    stackPointer += 16;
    __builtin_memcpy(bytes, &stackPointer, sizeof(stackPointer));
    return nullptr;
}

void writeError(const char* bytes, unsigned int length) {
    written.append(bytes, length);
}

const runtime::StackWalking walking = {
    .captureContext = captureContext, .lookupFunctionEntry = lookupFunctionEntry, .virtualUnwind = virtualUnwind};

struct Frame {
    std::string name;
    unsigned int line;
    unsigned int column;
    unsigned int caller = runtime::noFrame;
};

// Functions of 0x100 bytes at 0x1000, 0x2000 and so on, each one row from its start, at its frame.
std::vector<unsigned int> tableWords(const std::vector<unsigned int>& functionFrames,
                                     const std::vector<Frame>& frames) {
    const std::string file = "game.car";
    std::string texts = file;
    std::vector<unsigned int> words = {static_cast<unsigned int>(functionFrames.size()),
                                       static_cast<unsigned int>(functionFrames.size()),
                                       static_cast<unsigned int>(frames.size()), 0};
    for (unsigned int index = 0; index < functionFrames.size(); ++index) {
        words.insert(words.end(), {0x1000 * (index + 1), 0x100, index, 1});
    }
    for (const unsigned int frame : functionFrames) {
        words.insert(words.end(), {0, frame});
    }
    for (const Frame& frame : frames) {
        const auto name = static_cast<unsigned int>(texts.size());
        texts += frame.name;
        words.insert(words.end(), {name, static_cast<unsigned int>(frame.name.size()), 0,
                                   static_cast<unsigned int>(file.size()), frame.line, frame.column, frame.caller});
    }
    words[3] = static_cast<unsigned int>(texts.size());
    std::vector<unsigned int> textWords((texts.size() + 3) / 4, 0);
    __builtin_memcpy(textWords.data(), texts.data(), texts.size());
    words.insert(words.end(), textWords.begin(), textWords.end());
    return words;
}

// grow at 12:7, update at 30:5, the script at 41:1, fib at 5:12, and grow inlined into update.
const std::vector<unsigned int> table =
    tableWords({0, 1, 2, 3, 4}, {{"grow", 12, 7}, {"update", 30, 5}, {"", 41, 1}, {"fib", 5, 12}, {"grow", 12, 7, 1}});

// A return address in the function with that number, just after a call.
unsigned long long returnInto(unsigned int function) {
    return imageBase + 0x1000 * (function + 1) + 0x10;
}

std::string printed(std::vector<unsigned long long> addresses, const std::string& place,
                    const std::vector<unsigned int>& words = table) {
    stack = std::move(addresses);
    written.clear();
    runtime::caracalPrintStack(reinterpret_cast<const runtime::StackTable*>(words.data()), imageBase, &walking,
                               writeError, place.data(), static_cast<unsigned int>(place.size()));
    return written;
}

// A table of that many functions, each its own frame: f0 at line 1, f1 at line 2 and so on, so no two lines repeat.
std::vector<unsigned int> distinctTable(unsigned int count) {
    std::vector<unsigned int> functionFrames;
    std::vector<Frame> frames;
    for (unsigned int index = 0; index < count; ++index) {
        functionFrames.push_back(index);
        frames.push_back({.name = "f" + std::to_string(index), .line = index + 1, .column = 1});
    }
    return tableWords(functionFrames, frames);
}

} // namespace

TEST(theStackIsOneLineACallInnermostFirst) {
    const std::string text =
        printed({returnInto(9), imageBase + 0x9000, returnInto(0), returnInto(1), returnInto(2), outsideTheProgram},
                "game.car:12:7");
    CHECK_EQUAL(text, textLines({" --> game.car:12:7 in grow", "called from game.car:30:5 in update",
                                 "called from game.car:41:1"}));
}

TEST(anInlinedCallIsALineOfItsOwn) {
    const std::string text = printed({returnInto(9), returnInto(4), returnInto(2)}, "game.car:12:7");
    CHECK_EQUAL(text, textLines({" --> game.car:12:7 in grow", "called from game.car:30:5 in update",
                                 "called from game.car:41:1"}));
}

TEST(callsFromOnePlaceInARowFoldIntoOneLine) {
    std::vector<unsigned long long> addresses = {returnInto(9)};
    addresses.insert(addresses.end(), 9'998, returnInto(3));
    addresses.push_back(returnInto(2));
    const std::string text = printed(addresses, "game.car:4:13");
    CHECK_EQUAL(text, textLines({" --> game.car:4:13 in fib", "called from game.car:5:12 in fib, 9,997 times",
                                 "called from game.car:41:1"}));
}

// 152 lines, none repeating: the first 50 and the last 50 are shown, the 52 between counted.
TEST(aLongStackShowsFiftyLinesAtEachEnd) {
    std::vector<unsigned long long> addresses = {outsideTheProgram};
    for (unsigned int function = 0; function < 152; ++function) {
        addresses.push_back(returnInto(function));
    }
    const std::string text = printed(addresses, "game.car:1:1", distinctTable(152));
    CHECK_EQUAL(static_cast<int>(std::count(text.begin(), text.end(), '\n')), 101);
    CHECK(text.contains(textLines({"called from game.car:50:1 in f49", "\U00002026 52 calls left out \U00002026",
                                   "called from game.car:103:1 in f102"})));
    CHECK(text.ends_with("called from game.car:152:1 in f151\n"));
}

// update calls fib calls update, and so on: the cycle once, then its count (docs/design/errors.md).
TEST(aRepeatingCycleOfCallsFoldsIntoOneCount) {
    std::vector<unsigned long long> addresses = {returnInto(9), returnInto(0)};
    for (int cycle = 0; cycle < 1000; ++cycle) {
        addresses.insert(addresses.end(), {returnInto(1), returnInto(3)});
    }
    addresses.push_back(returnInto(2));
    CHECK_EQUAL(
        printed(addresses, "game.car:12:7"),
        textLines({" --> game.car:12:7 in grow", "called from game.car:30:5 in update",
                   "called from game.car:5:12 in fib", "\U00002026 the 2 calls above repeat 999 more times \U00002026",
                   "called from game.car:41:1"}));
}

// fib, fib, update: the cycle is all three, not fib's two in a row.
TEST(aCycleHoldingARepeatFoldsWhole) {
    std::vector<unsigned long long> addresses = {returnInto(9), returnInto(0)};
    for (int cycle = 0; cycle < 100; ++cycle) {
        addresses.insert(addresses.end(), {returnInto(3), returnInto(3), returnInto(1)});
    }
    addresses.push_back(returnInto(2));
    CHECK_EQUAL(
        printed(addresses, "game.car:12:7"),
        textLines({" --> game.car:12:7 in grow", "called from game.car:5:12 in fib", "called from game.car:5:12 in fib",
                   "called from game.car:30:5 in update",
                   "\U00002026 the 3 calls above repeat 99 more times \U00002026", "called from game.car:41:1"}));
}

// A cycle seen twice folds nothing: four lines read as easily as three.
TEST(aCycleSeenOnlyTwiceIsNotFolded) {
    const std::string text = printed(
        {returnInto(9), returnInto(0), returnInto(1), returnInto(3), returnInto(1), returnInto(3), returnInto(2)},
        "game.car:12:7");
    CHECK_EQUAL(text, textLines({" --> game.car:12:7 in grow", "called from game.car:30:5 in update",
                                 "called from game.car:5:12 in fib", "called from game.car:30:5 in update",
                                 "called from game.car:5:12 in fib", "called from game.car:41:1"}));
}

// What's left of a cycle after its last whole copy prints as usual lines.
TEST(aCyclesUnfinishedCopyPrintsAsLines) {
    std::vector<unsigned long long> addresses = {returnInto(9), returnInto(0)};
    for (int cycle = 0; cycle < 5; ++cycle) {
        addresses.insert(addresses.end(), {returnInto(1), returnInto(3)});
    }
    addresses.insert(addresses.end(), {returnInto(1), returnInto(2)});
    CHECK_EQUAL(
        printed(addresses, "game.car:12:7"),
        textLines({" --> game.car:12:7 in grow", "called from game.car:30:5 in update",
                   "called from game.car:5:12 in fib", "\U00002026 the 2 calls above repeat 4 more times \U00002026",
                   "called from game.car:30:5 in update", "called from game.car:41:1"}));
}

TEST(aStackOutsideTheTableShowsOnlyThePlace) {
    CHECK_EQUAL(printed({returnInto(9), outsideTheProgram}, "game.car:1:1"), std::string(" --> game.car:1:1\n"));
}

namespace {

// A stack overflow's walk starts from the context Windows saved where it broke, whose first address is the faulting
// instruction itself, not a return address.
std::string printedFromFault(std::vector<unsigned long long> addresses) {
    stack = std::move(addresses);
    written.clear();
    alignas(runtime::contextAlignment) unsigned char context[runtime::contextBytes] = {};
    captureContext(context);
    runtime::caracalPrintStackFrom(reinterpret_cast<const runtime::StackTable*>(table.data()), imageBase, &walking,
                                   writeError, context);
    return written;
}

} // namespace

// The fault at grow's first byte: as a return address it would look up the byte before, outside grow.
TEST(anOverflowsStackStartsAtTheFaultingInstruction) {
    const std::string text = printedFromFault({imageBase + 0x1000, returnInto(1), returnInto(2)});
    CHECK_EQUAL(text, textLines({" --> game.car:12:7 in grow", "called from game.car:30:5 in update",
                                 "called from game.car:41:1"}));
}

TEST(anOverflowsDeepRecursionFolds) {
    std::vector<unsigned long long> addresses = {imageBase + 0x4000 + 0x20};
    addresses.insert(addresses.end(), 174'758, returnInto(3));
    addresses.push_back(returnInto(2));
    const std::string text = printedFromFault(addresses);
    CHECK_EQUAL(text, textLines({" --> game.car:5:12 in fib", "called from game.car:5:12 in fib, 174,758 times",
                                 "called from game.car:41:1"}));
}

// A fault in Windows' own code, outside the table: the place is the first frame the table knows.
TEST(anOverflowOutsideTheProgramStartsAtItsFirstKnownFrame) {
    const std::string text = printedFromFault({outsideTheProgram, returnInto(0), returnInto(2)});
    CHECK_EQUAL(text, textLines({" --> game.car:12:7 in grow", "called from game.car:41:1"}));
}
