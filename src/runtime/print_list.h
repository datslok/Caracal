#pragma once

/*
 * Printing a list (docs/design/list-printing.md): `[1, 2, 3]`, each element as `print` writes it alone; past
 * listSummaryPast elements a summary, the first and last listSummaryEnds and the length, `[0, 1, 2, ..., 998, 999,
 * 1000] (1,001 elements)`, unless all of it is asked for. The text is laid out in a buffer and written a chunk at a
 * time, so a long list takes a few writes, not one per element. One printer per kind of element, so a program carries
 * only the formatting its lists use, as single values do (print_cell.cpp).
 */

#include "runtime/allocator.h"

namespace runtime {

// Writes bytes to standard output.
using WriteOutput = void (*)(const char* bytes, unsigned int length);

// The text a list printer gathers before writing it: room for many elements, and at least one of the longest, a
// decimal with mostDecimals digits (cellTextBytes).
inline constexpr unsigned int listTextBytes = 4096;

extern "C" {

// Whole numbers of 1, 2, 4 or 8 bytes each, signed or not; `ending` follows the `]` unless it is 0.
void caracalPrintListSigned(const void* elements, Size length, Size elementBytes, bool all, int ending,
                            WriteOutput write);
void caracalPrintListUnsigned(const void* elements, Size length, Size elementBytes, bool all, int ending,
                              WriteOutput write);
// true or false, a byte each.
void caracalPrintListBool(const void* elements, Size length, bool all, int ending, WriteOutput write);
// f64s, and f32s, each as its own type prints (docs/design/numbers.md).
void caracalPrintListDecimal(const void* elements, Size length, bool all, int ending, WriteOutput write);
void caracalPrintListF32(const void* elements, Size length, bool all, int ending, WriteOutput write);
// f64s or f32s (elementBytes 8 or 4) with `decimals` digits after the point, as `print(x, decimals = 2)`.
void caracalPrintListFixed(const void* elements, Size length, Size elementBytes, int decimals, bool all, int ending,
                           WriteOutput write);
}

} // namespace runtime
