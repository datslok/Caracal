#pragma once

/*
 * The table a program names its call stack from (docs/design/errors.md): the compiler writes it after codegen, from
 * LLVM's line tables (src/codegen/stack_table.cpp), and the program looks return addresses up in it. Four parts one
 * after another, every field 32 bits, so the compiler's LLVM struct and these structs lay it out alike:
 *
 *   StackTable, then its functions, rows, frames, and the texts (names and file names, each once).
 *
 * Addresses are image-relative, as Windows' own unwind table's are. A row is where a stretch of a function's code
 * starts and the frame its code is in; a frame is a function's name and a place in it, and for an inlined call, the
 * frame of the call that brought it in (docs/architecture/runtime.md).
 */

namespace runtime {

// The program's table, by name, in a section of its own.
inline constexpr const char* stackTableName = "caracalStackTable";
inline constexpr const char* stackTableSection = ".cstack";

// No frame: an address outside the table's functions, or a frame called from no other.
inline constexpr unsigned int noFrame = 0xFFFFFFFFu;

struct StackTable {
    unsigned int functionCount;
    unsigned int rowCount;
    unsigned int frameCount;
    unsigned int textBytes;
};

struct StackFunction {
    unsigned int start;
    unsigned int size;
    unsigned int firstRow;
    unsigned int rowCount;
};

// Rows are in order of their offsets from the function's start.
struct StackRow {
    unsigned int offset;
    unsigned int frame;
};

// Texts are offsets into the table's texts with their lengths; lines and columns count from 1, 0 for none.
struct StackFrame {
    unsigned int name;
    unsigned int nameLength;
    unsigned int file;
    unsigned int fileLength;
    unsigned int line;
    unsigned int column;
    unsigned int caller;
};

inline const StackFunction* stackFunctions(const StackTable* table) {
    return reinterpret_cast<const StackFunction*>(table + 1);
}

inline const StackRow* stackRows(const StackTable* table) {
    return reinterpret_cast<const StackRow*>(stackFunctions(table) + table->functionCount);
}

inline const StackFrame* stackFrames(const StackTable* table) {
    return reinterpret_cast<const StackFrame*>(stackRows(table) + table->rowCount);
}

inline const char* stackTexts(const StackTable* table) {
    return reinterpret_cast<const char*>(stackFrames(table) + table->frameCount);
}

// At most this many stack lines at each end, innermost and outermost; those between are counted, not shown
// (docs/design/errors.md).
inline constexpr unsigned int stackLinesEachEnd = 50;

// The longest cycle of calls folded into one count, `even` calling `odd` calling `even` being 2
// (docs/design/errors.md); longer ones print line by line.
inline constexpr unsigned int maxCycleCalls = 32;

// Windows' calls for walking a stack, passed in by the program, so every call into Windows stays in one place
// (src/lower/windows_calls.cpp) and tests can pass their own: RtlCaptureContext, RtlLookupFunctionEntry and
// RtlVirtualUnwind, from kernel32 (docs/research/CALL_STACK.md).
struct StackWalking {
    void (*captureContext)(void* context);
    void* (*lookupFunctionEntry)(unsigned long long address, unsigned long long* imageBase, void* history);
    void* (*virtualUnwind)(unsigned int handlerType, unsigned long long imageBase, unsigned long long address,
                           void* functionEntry, void* context, void** handlerData, unsigned long long* frame,
                           void* contextPointers);
};

// Writes bytes to standard error.
using WriteError = void (*)(const char* bytes, unsigned int length);

// Windows' CONTEXT on x86-64, of which the walk reads two registers (docs/research/CALL_STACK.md).
inline constexpr unsigned int contextBytes = 1232;
inline constexpr unsigned int contextAlignment = 16;
inline constexpr unsigned int contextStackPointer = 152;
inline constexpr unsigned int contextInstructionPointer = 248;

extern "C" {

/*
 * A run-time error's place and call stack, after its message (docs/design/errors.md): " --> " and the place, which
 * the compiler worked out, with the function it is in; then a "called from" line for each call out to the script,
 * inlined ones too, named from the table. Lines from one place in a row fold into one, then at most
 * stackLinesEachEnd at each end are shown. Frames outside the table, the runtime's and Windows', are left out.
 */
void caracalPrintStack(const StackTable* table, unsigned long long imageBase, const StackWalking* walking,
                       WriteError write, const char* place, unsigned int placeLength);

// The stack from a context Windows saved where the program broke, as a stack overflow's handler gets it: its first
// address is the faulting instruction, its frame the error's place, " --> file:line:column in name". The context is
// only read.
void caracalPrintStackFrom(const StackTable* table, unsigned long long imageBase, const StackWalking* walking,
                           WriteError write, const void* faultContext);

// The innermost frame of the code at the image-relative address, or noFrame. For a return address, look up the
// address before it: the call, not what follows it (docs/research/CALL_STACK.md).
unsigned int caracalStackFrame(const StackTable* table, unsigned int address);
}

} // namespace runtime
