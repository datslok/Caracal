#include "runtime/stack_table.h"

namespace runtime {

namespace {

unsigned long long readWord(const unsigned char* bytes) {
    unsigned long long value;
    __builtin_memcpy(&value, bytes, sizeof(value));
    return value;
}

void writeWord(unsigned char* bytes, unsigned long long value) {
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

// The stack's lines, innermost first: the frame of each return address in the table, then the frames of the calls
// that inlined its code.
class StackLines {
public:
    StackLines(const StackTable* table, unsigned long long imageBase, const StackWalking& walking,
               unsigned char* context, bool startsAtFault)
        : table(table), imageBase(imageBase), addresses(walking, context, startsAtFault) {}

    // The next line's frame, or noFrame at the stack's end.
    unsigned int next() {
        if (caller != noFrame) {
            const unsigned int frame = caller;
            caller = stackFrames(table)[frame].caller;
            return frame;
        }
        for (unsigned long long address = addresses.next(); address != 0; address = addresses.next()) {
            const unsigned long long offset = address - imageBase;
            if (address <= imageBase || offset > 0xFFFFFFFFull) {
                continue;
            }
            // The address before a return address: the call, not what follows it.
            const auto looked = static_cast<unsigned int>(addresses.wasFault() ? offset : offset - 1);
            const unsigned int frame = caracalStackFrame(table, looked);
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
    ReturnAddresses addresses;
    unsigned int caller = noFrame;
};

// One printed line: a frame and how many lines in a row it stands for; or, when cycleCalls isn't 0, the line saying
// the cycle of that many lines above repeats `calls` more times.
struct Group {
    unsigned int frame;
    unsigned long long calls;
    unsigned int cycleCalls = 0;
};

// Texts are kept once each in the table, so equal offsets are equal texts.
bool samePlace(const StackTable* table, unsigned int first, unsigned int second) {
    const StackFrame& a = stackFrames(table)[first];
    const StackFrame& b = stackFrames(table)[second];
    return a.name == b.name && a.file == b.file && a.line == b.line && a.column == b.column;
}

// Room to look three copies of the longest folded cycle ahead, a power of two.
inline constexpr unsigned int lookaheadFrames = 128;
static_assert(3 * maxCycleCalls <= lookaheadFrames);

// The stack's next lines, looked ahead into without walking twice: a ring of their frames.
class Lookahead {
public:
    explicit Lookahead(StackLines& lines) : lines(lines) {}

    // The frame `ahead` lines on, noFrame past the stack's end; ahead is under lookaheadFrames.
    unsigned int at(unsigned int ahead) {
        while (count <= ahead) {
            // A walk that ended may not be asked again: a broken one would carry on from where it stopped.
            const unsigned int frame = ended ? noFrame : lines.next();
            ended = frame == noFrame;
            frames[(start + count) % lookaheadFrames] = frame;
            ++count;
        }
        return frames[(start + ahead) % lookaheadFrames];
    }

    void skip(unsigned int lineCount) {
        at(lineCount - 1);
        start = (start + lineCount) % lookaheadFrames;
        count -= lineCount;
    }

private:
    StackLines& lines;
    unsigned int frames[lookaheadFrames];
    unsigned int start = 0;
    unsigned int count = 0;
    bool ended = false;
};

// The stack's lines with repeats folded (docs/design/errors.md): the same place in a row as one line with its count;
// a cycle of up to maxCycleCalls lines seen at least three times in a row as one copy, then a line counting the rest.
// The first line, the error's own, is never folded.
class Groups {
public:
    Groups(const StackTable* table, unsigned long long imageBase, const StackWalking& walking, unsigned char* context,
           bool startsAtFault)
        : table(table), lines(table, imageBase, walking, context, startsAtFault), ahead(lines) {}

    bool next(Group& group) {
        if (bodyLeft > 0) {
            --bodyLeft;
            return single(group);
        }
        if (cycleCalls > 0) {
            return cycleCount(group);
        }
        if (ahead.at(0) == noFrame) {
            return false;
        }
        if (first) {
            first = false;
            return single(group);
        }
        const unsigned int length = cycleLength();
        if (length >= 2) {
            for (unsigned int index = 0; index < length; ++index) {
                cycle[index] = ahead.at(index);
            }
            cycleCalls = length;
            bodyLeft = length - 1;
            return single(group);
        }
        return run(group);
    }

private:
    bool single(Group& group) {
        group = {.frame = ahead.at(0), .calls = 1};
        ahead.skip(1);
        return true;
    }

    // The same place in a row, as one line.
    bool run(Group& group) {
        group = {.frame = ahead.at(0), .calls = 1};
        ahead.skip(1);
        while (ahead.at(0) != noFrame && samePlace(table, group.frame, ahead.at(0))) {
            ++group.calls;
            ahead.skip(1);
        }
        return true;
    }

    // The copies after the one printed, counted as they are walked, and the line saying so.
    bool cycleCount(Group& group) {
        unsigned long long repeats = 0;
        while (copyAhead()) {
            ahead.skip(cycleCalls);
            ++repeats;
        }
        group = {.frame = noFrame, .calls = repeats, .cycleCalls = cycleCalls};
        cycleCalls = 0;
        return true;
    }

    bool copyAhead() {
        for (unsigned int index = 0; index < cycleCalls; ++index) {
            const unsigned int frame = ahead.at(index);
            if (frame == noFrame || !samePlace(table, frame, cycle[index])) {
                return false;
            }
        }
        return true;
    }

    // The shortest cycle starting here seen three times in a row, or 0. A single place counts too, so a run inside a
    // longer cycle (fib, fib, update) isn't mistaken for the cycle.
    unsigned int cycleLength() {
        for (unsigned int length = 1; length <= maxCycleCalls; ++length) {
            if (repeatsAhead(length)) {
                return length;
            }
        }
        return 0;
    }

    bool repeatsAhead(unsigned int length) {
        for (unsigned int index = length; index < 3 * length; ++index) {
            const unsigned int frame = ahead.at(index);
            if (frame == noFrame || !samePlace(table, frame, ahead.at(index - length))) {
                return false;
            }
        }
        return true;
    }

    const StackTable* table;
    StackLines lines;
    Lookahead ahead;
    unsigned int cycle[maxCycleCalls];
    unsigned int cycleCalls = 0;
    unsigned int bodyLeft = 0;
    bool first = true;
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

    // Digits in groups of three, as "9,997".
    void number(unsigned long long value, bool grouped) {
        char digits[32];
        unsigned int start = sizeof(digits);
        unsigned int count = 0;
        do {
            if (grouped && count > 0 && count % 3 == 0) {
                digits[--start] = ',';
            }
            digits[--start] = static_cast<char>('0' + value % 10);
            value /= 10;
            ++count;
        } while (value != 0);
        write(digits + start, sizeof(digits) - start);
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

// Where a walk starts: a context and whether it was saved at a fault. Each walk works on its own copy.
struct WalkStart {
    const unsigned char* context;
    bool atFault;
};

class Walk {
public:
    Walk(const StackTable* table, unsigned long long imageBase, const StackWalking& walking, WalkStart start)
        : groups(table, imageBase, walking, copied(start.context), start.atFault) {}

    bool next(Group& group) {
        return groups.next(group);
    }

private:
    // Word by word through a volatile pointer: clang would turn a plain copy this size into a call to memcpy, which
    // programs have only when their own code needs it.
    unsigned char* copied(const unsigned char* from) {
        volatile unsigned long long* to = reinterpret_cast<volatile unsigned long long*>(context);
        for (unsigned int word = 0; word < contextBytes / sizeof(unsigned long long); ++word) {
            to[word] = readWord(from + word * sizeof(unsigned long long));
        }
        return context;
    }

    alignas(contextAlignment) unsigned char context[contextBytes];
    Groups groups;
};

// Two walks: the first counts the lines, so the second knows which are the outermost. Without a place, the first
// line's own frame is the place.
void printStack(const StackTable* table, unsigned long long imageBase, const StackWalking& walking, WriteError write,
                WalkStart start, const char* place, unsigned int placeLength) {
    Group group;
    unsigned long long total = 0;
    for (Walk counting(table, imageBase, walking, start); counting.next(group);) {
        ++total;
    }

    ErrorText out(write);
    out.literal(" --> ");
    Walk walk(table, imageBase, walking, start);
    if (walk.next(group)) {
        if (place != nullptr) {
            out.text(place, placeLength);
            out.functionName(table, group.frame);
        } else {
            out.frame(table, group.frame);
        }
    } else if (place != nullptr) {
        out.text(place, placeLength);
    }
    out.literal("\n");
    unsigned long long hidden = 0;
    for (unsigned long long index = 1; walk.next(group); ++index) {
        if (index >= stackLinesEachEnd && index + stackLinesEachEnd < total) {
            hidden += group.cycleCalls > 0 ? group.calls * group.cycleCalls : group.calls;
            continue;
        }
        if (hidden > 0) {
            out.literal("\U00002026 ");
            out.number(hidden, true);
            if (hidden == 1) {
                out.literal(" call left out \U00002026\n");
            } else {
                out.literal(" calls left out \U00002026\n");
            }
            hidden = 0;
        }
        if (group.cycleCalls > 0) {
            out.literal("\U00002026 the ");
            out.number(group.cycleCalls, true);
            out.literal(" calls above repeat ");
            out.number(group.calls, true);
            out.literal(" more times \U00002026\n");
            continue;
        }
        out.literal("called from ");
        out.frame(table, group.frame);
        if (group.calls > 1) {
            out.literal(", ");
            out.number(group.calls, true);
            out.literal(" times");
        }
        out.literal("\n");
    }
}

} // namespace

// The context is captured here, in the function that stays running while the walks read the frames above it.
extern "C" void caracalPrintStack(const StackTable* table, unsigned long long imageBase, const StackWalking* walking,
                                  WriteError write, const char* place, unsigned int placeLength) {
    alignas(contextAlignment) unsigned char context[contextBytes];
    walking->captureContext(context);
    printStack(table, imageBase, *walking, write, {.context = context, .atFault = false}, place, placeLength);
}

extern "C" void caracalPrintStackFrom(const StackTable* table, unsigned long long imageBase,
                                      const StackWalking* walking, WriteError write, const void* faultContext) {
    printStack(table, imageBase, *walking, write,
               {.context = static_cast<const unsigned char*>(faultContext), .atFault = true}, nullptr, 0);
}

} // namespace runtime
