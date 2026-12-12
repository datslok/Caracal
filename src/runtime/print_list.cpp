#include "runtime/print_list.h"

#include "runtime/list_text.h"
#include "runtime/runtime.h"
#include "runtime/write_text.h"

namespace runtime {

namespace {

// `format(index, text)` writes the element at `index` and returns its length, at most cellTextBytes.
template <typename Format>
void printList(Size length, bool all, int ending, WriteOutput write, Format format) {
    ListText text(write);
    gatherList(text, length, !all && length > listSummaryPast, oneLine,
               [&](Size index) { text.wrote(format(index, text.room())); });
    endList(text, ending);
}

// The element at `index` of whole numbers `elementBytes` wide, widened to 64 bits as its type's sign says.
long long signedElement(const void* elements, Size index, Size elementBytes) {
    switch (elementBytes) {
    case 1:
        return static_cast<const signed char*>(elements)[index];
    case 2:
        return static_cast<const short*>(elements)[index];
    case 4:
        return static_cast<const int*>(elements)[index];
    default:
        return static_cast<const long long*>(elements)[index];
    }
}

unsigned long long unsignedElement(const void* elements, Size index, Size elementBytes) {
    switch (elementBytes) {
    case 1:
        return static_cast<const unsigned char*>(elements)[index];
    case 2:
        return static_cast<const unsigned short*>(elements)[index];
    case 4:
        return static_cast<const unsigned int*>(elements)[index];
    default:
        return static_cast<const unsigned long long*>(elements)[index];
    }
}

double decimalElement(const void* elements, Size index, Size elementBytes) {
    if (elementBytes == sizeof(float)) {
        return static_cast<const float*>(elements)[index];
    }
    return static_cast<const double*>(elements)[index];
}

} // namespace

extern "C" {

void caracalPrintListSigned(const void* elements, Size length, Size elementBytes, bool all, int ending,
                            WriteOutput write) {
    printList(length, all, ending, write,
              [&](Size index, char* text) { return writeSigned(signedElement(elements, index, elementBytes), text); });
}

void caracalPrintListUnsigned(const void* elements, Size length, Size elementBytes, bool all, int ending,
                              WriteOutput write) {
    printList(length, all, ending, write, [&](Size index, char* text) {
        return writeDigits(unsignedElement(elements, index, elementBytes), text);
    });
}

// Only the lowest bit is read, so a byte holding more than 0 or 1 still prints as one of the two.
void caracalPrintListBool(const void* elements, Size length, bool all, int ending, WriteOutput write) {
    printList(length, all, ending, write, [&](Size index, char* text) {
        const bool value = (static_cast<const unsigned char*>(elements)[index] & 1) != 0;
        return writeWord(value ? "true" : "false", text);
    });
}

void caracalPrintListDecimal(const void* elements, Size length, bool all, int ending, WriteOutput write) {
    printList(length, all, ending, write, [&](Size index, char* text) {
        return caracalFormatDecimal(static_cast<const double*>(elements)[index], text);
    });
}

void caracalPrintListF32(const void* elements, Size length, bool all, int ending, WriteOutput write) {
    printList(length, all, ending, write, [&](Size index, char* text) {
        return caracalFormatF32(static_cast<const float*>(elements)[index], text);
    });
}

void caracalPrintListFixed(const void* elements, Size length, Size elementBytes, int decimals, bool all, int ending,
                           WriteOutput write) {
    printList(length, all, ending, write, [&](Size index, char* text) {
        return caracalFormatFixed(decimalElement(elements, index, elementBytes), decimals, text);
    });
}
}

} // namespace runtime
