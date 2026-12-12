#pragma once

/*
 * Walking a call stack and naming its lines from the program's table (src/runtime/stack_table.h), for a run-time
 * error's stack (stack_print.cpp) and the leak report's (leak_stacks.cpp, leak_report.cpp).
 */

#include "runtime/stack_table.h"
#include "runtime/write_text.h"

// No standard headers here: the target has no C library.

namespace runtime {

inline unsigned long long readWord(const unsigned char* bytes) {
    unsigned long long value;
    __builtin_memcpy(&value, bytes, sizeof(value));
    return value;
}

inline void writeWord(unsigned char* bytes, unsigned long long value) {
    __builtin_memcpy(bytes, &value, sizeof(value));
}

// The return addresses on the stack, innermost first, walked by Windows' unwind tables from a captured context. The
// function that captured it must still be running, or the frames the walk reads are gone. A context saved at a fault
// first gives the faulting instruction's own address.
class ReturnAddresses {
public:
    ReturnAddresses(const StackWalking& walking, unsigned char* context, bool startsAtFault)
        : walking(walking), context(context), faultPending(startsAtFault) {}

    // The next return address, or 0 at the stack's end.
    unsigned long long next() {
        atFault = faultPending;
        if (faultPending) {
            faultPending = false;
            return readWord(context + contextInstructionPointer);
        }
        const unsigned long long address = readWord(context + contextInstructionPointer);
        const unsigned long long stack = readWord(context + contextStackPointer);
        if (address == 0) {
            return 0;
        }
        unsigned long long imageBase = 0;
        if (void* entry = walking.lookupFunctionEntry(address, &imageBase, nullptr)) {
            void* handlerData = nullptr;
            unsigned long long frame = 0;
            walking.virtualUnwind(0, imageBase, address, entry, context, &handlerData, &frame, nullptr);
        } else {
            // A leaf, which has no entry: its return address is at the stack's top.
            writeWord(context + contextInstructionPointer, *reinterpret_cast<const unsigned long long*>(stack));
            writeWord(context + contextStackPointer, stack + sizeof(unsigned long long));
        }
        // A walk that doesn't move outward is broken: stop rather than loop.
        if (readWord(context + contextStackPointer) <= stack) {
            return 0;
        }
        return readWord(context + contextInstructionPointer);
    }

    // Whether the last address was the faulting instruction, not a return address.
    bool wasFault() const {
        return atFault;
    }

private:
    const StackWalking& walking;
    unsigned char* context;
    bool faultPending;
    bool atFault = false;
};

// The innermost frame of the call at a return address, or of the instruction at a fault; noFrame outside the table.
inline unsigned int frameAt(const StackTable* table, unsigned long long imageBase, unsigned long long address,
                            bool atFault) {
    const unsigned long long offset = address - imageBase;
    if (address <= imageBase || offset > 0xFFFFFFFFull) {
        return noFrame;
    }
    // The address before a return address: the call, not what follows it.
    return caracalStackFrame(table, static_cast<unsigned int>(atFault ? offset : offset - 1));
}

// The stack's lines, innermost first: the frame of each return address in the table, then the frames of the calls
// that inlined its code. Addresses gives next(), 0 at the end, and wasFault().
template <typename Addresses>
class StackLines {
public:
    StackLines(const StackTable* table, unsigned long long imageBase, Addresses addresses)
        : table(table), imageBase(imageBase), addresses(addresses) {}

    // The next line's frame, or noFrame at the stack's end.
    unsigned int next() {
        if (caller != noFrame) {
            const unsigned int frame = caller;
            caller = stackFrames(table)[frame].caller;
            return frame;
        }
        for (unsigned long long address = addresses.next(); address != 0; address = addresses.next()) {
            const unsigned int frame = frameAt(table, imageBase, address, addresses.wasFault());
            if (frame != noFrame) {
                caller = stackFrames(table)[frame].caller;
                return frame;
            }
        }
        return noFrame;
    }

private:
    const StackTable* table;
    unsigned long long imageBase;
    Addresses addresses;
    unsigned int caller = noFrame;
};

class ErrorText {
public:
    explicit ErrorText(WriteError write) : write(write) {}

    template <unsigned int length>
    void literal(const char (&bytes)[length]) {
        write(bytes, length - 1);
    }

    void text(const char* bytes, unsigned int length) {
        if (length > 0) {
            write(bytes, length);
        }
    }

    // Counts in groups of three, as "9,997"; lines and columns plain.
    void number(unsigned long long value, bool grouped) {
        char digits[groupedDigitsMost];
        const int length = grouped ? writeGroupedDigits(value, digits) : writeDigits(value, digits);
        write(digits, static_cast<unsigned int>(length));
    }

    // "file:line:column", then " in " and the function's name; the script's lines have no name.
    void frame(const StackTable* table, unsigned int index) {
        const StackFrame& frame = stackFrames(table)[index];
        text(stackTexts(table) + frame.file, frame.fileLength);
        literal(":");
        number(frame.line, false);
        literal(":");
        number(frame.column, false);
        functionName(table, index);
    }

    void functionName(const StackTable* table, unsigned int index) {
        const StackFrame& frame = stackFrames(table)[index];
        if (frame.nameLength > 0) {
            literal(" in ");
            text(stackTexts(table) + frame.name, frame.nameLength);
        }
    }

private:
    WriteError write;
};

} // namespace runtime
