#pragma once

#include "runtime/stack_table.h"

#include <cstddef>
#include <string>
#include <vector>

// A made-up call stack walked by stand-ins for Windows' calls, and a hand-made stack table to name it from: for the
// tests of what the runtime prints from a stack (stack_print_test.cpp, leak_stacks_test.cpp).

namespace fake {

inline constexpr unsigned long long imageBase = 0x140000000;
// An address outside the program, as Windows' own frames are.
inline constexpr unsigned long long outsideTheProgram = 0x7FF800000000;

// The made-up stack: the capturing function's own address first, then the return addresses, innermost first. The
// stack pointer says how far a walk has come, 16 bytes a frame from stackStart, as a real context carries its place.
inline std::vector<unsigned long long> stack;
inline constexpr unsigned long long stackStart = 0x1000;
inline char functionEntry = 0;

inline void setInstructionPointer(void* context, unsigned long long address) {
    __builtin_memcpy(static_cast<unsigned char*>(context) + runtime::contextInstructionPointer, &address,
                     sizeof(address));
}

inline void captureContext(void* context) {
    setInstructionPointer(context, stack.empty() ? 0 : stack[0]);
    const unsigned long long stackPointer = stackStart;
    __builtin_memcpy(static_cast<unsigned char*>(context) + runtime::contextStackPointer, &stackPointer,
                     sizeof(stackPointer));
}

inline void* lookupFunctionEntry(unsigned long long, unsigned long long* base, void*) {
    *base = imageBase;
    return &functionEntry;
}

inline void* virtualUnwind(unsigned int, unsigned long long, unsigned long long, void*, void* context, void**,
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

inline const runtime::StackWalking walking = {
    .captureContext = captureContext, .lookupFunctionEntry = lookupFunctionEntry, .virtualUnwind = virtualUnwind};

struct Frame {
    std::string name;
    unsigned int line;
    unsigned int column;
    unsigned int caller = runtime::noFrame;
};

// Functions of 0x100 bytes at 0x1000, 0x2000 and so on, each one row from its start, at its frame.
inline std::vector<unsigned int> tableWords(const std::vector<unsigned int>& functionFrames,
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
inline const std::vector<unsigned int> table =
    tableWords({0, 1, 2, 3, 4}, {{"grow", 12, 7}, {"update", 30, 5}, {"", 41, 1}, {"fib", 5, 12}, {"grow", 12, 7, 1}});

inline const runtime::StackTable* tableOf(const std::vector<unsigned int>& words) {
    return reinterpret_cast<const runtime::StackTable*>(words.data());
}

// A return address in the function with that number, just after a call.
inline unsigned long long returnInto(unsigned int function) {
    return imageBase + 0x1000 * (function + 1) + 0x10;
}

} // namespace fake
