#pragma once

/*
 * Printing a list of tuples, structs or lists (docs/design/list-printing.md): on one line if it fits in listLineWidth
 * characters, otherwise an element a line; past rowSummaryPast elements a summary, unless all of it is asked for. The
 * compiler makes one function per element type, which gathers an element's text through the functions below
 * (src/lower/element_printers.h); the layout and the writing are here, the same for every type.
 */

#include "runtime/print_list.h"

namespace runtime {

class ListText;

// Gathers the element's text, its decimals with `decimals` digits if the function was made for that.
using GatherElement = void (*)(const void* element, int decimals, ListText* text);

extern "C" {

// `ending` follows the list unless it is 0.
void caracalPrintRows(const void* elements, Size length, Size elementBytes, GatherElement gatherElement, int decimals,
                      bool all, int ending, WriteOutput write);

// One tuple or struct holding a list, gathered as an element is: on one line, the lists inside it cut as rows are.
void caracalPrintGathered(const void* value, GatherElement gather, int decimals, bool all, int ending,
                          WriteOutput write);

// A list inside the printed one, on one line whatever its length; a summary past rowSummaryPast elements, unless
// all is asked for.
void caracalGatherList(ListText* text, const void* elements, Size length, Size elementBytes,
                       GatherElement gatherElement, int decimals);
void caracalGatherText(ListText* text, const char* bytes, unsigned int length);
// Each as `print` writes it alone (docs/design/numbers.md).
void caracalGatherSigned(ListText* text, long long value);
void caracalGatherUnsigned(ListText* text, unsigned long long value);
void caracalGatherBool(ListText* text, bool value);
void caracalGatherDecimal(ListText* text, double value);
void caracalGatherF32(ListText* text, float value);
void caracalGatherFixed(ListText* text, double value, int decimals);
}

} // namespace runtime
