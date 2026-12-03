#include "runtime/stack_table.h"

namespace runtime {

namespace {

// The last row starting at or before the offset, by halving: rows are in order of their offsets.
unsigned int frameInFunction(const StackTable* table, const StackFunction& function, unsigned int offset) {
    const StackRow* rows = stackRows(table) + function.firstRow;
    unsigned int low = 0;
    unsigned int high = function.rowCount;
    while (low < high) {
        const unsigned int middle = low + (high - low) / 2;
        if (rows[middle].offset <= offset) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low == 0 ? noFrame : rows[low - 1].frame;
}

} // namespace

// The functions are searched one by one: the linker places them, so their order isn't known when the table is
// written. A lookup happens only when a program stops with an error.
extern "C" unsigned int caracalStackFrame(const StackTable* table, unsigned int address) {
    const StackFunction* functions = stackFunctions(table);
    for (unsigned int index = 0; index < table->functionCount; ++index) {
        // Unsigned, so an address before the start wraps around and is too large.
        const unsigned int offset = address - functions[index].start;
        if (offset < functions[index].size) {
            return frameInFunction(table, functions[index], offset);
        }
    }
    return noFrame;
}

} // namespace runtime
