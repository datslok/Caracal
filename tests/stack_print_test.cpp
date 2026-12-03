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

std::string printed(std::vector<unsigned long long> addresses, const std::string& place) {
    stack = std::move(addresses);
    written.clear();
    runtime::caracalPrintStack(reinterpret_cast<const runtime::StackTable*>(table.data()), imageBase, &walking,
                               writeError, place.data(), static_cast<unsigned int>(place.size()));
    return written;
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

// 152 lines: the first 50 and the last 50 are shown, the 52 between counted.
TEST(aLongStackShowsFiftyLinesAtEachEnd) {
    std::vector<unsigned long long> addresses = {returnInto(9), returnInto(0)};
    for (int call = 0; call < 150; ++call) {
        addresses.push_back(returnInto(call % 2 == 0 ? 1 : 3));
    }
    addresses.push_back(returnInto(2));
    const std::string text = printed(addresses, "game.car:12:7");
    CHECK_EQUAL(static_cast<int>(std::count(text.begin(), text.end(), '\n')), 101);
    CHECK(text.contains("called from game.car:30:5 in update\n\U00002026 52 calls left out \U00002026\ncalled from"));
    CHECK(text.ends_with("called from game.car:5:12 in fib\ncalled from game.car:41:1\n"));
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
