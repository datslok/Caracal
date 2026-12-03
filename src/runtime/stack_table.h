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

extern "C" {

// The innermost frame of the code at the image-relative address, or noFrame. For a return address, look up the
// address before it: the call, not what follows it (docs/research/CALL_STACK.md).
unsigned int caracalStackFrame(const StackTable* table, unsigned int address);
}

} // namespace runtime
