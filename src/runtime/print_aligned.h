#pragma once

/*
 * Printing a list of lists of numbers with its columns lined up, `print(grid, aligned = true)` (docs/design/lists.md):
 * a row a line, gathered twice, once to measure each column and once to print.
 */

#include "runtime/lists.h"
#include "runtime/print_rows.h"

namespace runtime {

extern "C" {

// `gatherRow` gathers a row, as for caracalPrintRows, which prints the grid if it isn't to be `aligned` or has no
// rows. `heap` gives pages for the widths of a row longer than a summary shows.
void caracalPrintAligned(const ListParts* rows, Size length, GatherElement gatherRow, int decimals, bool all,
                         bool aligned, int ending, WriteOutput write, Heap* heap);
}

} // namespace runtime
