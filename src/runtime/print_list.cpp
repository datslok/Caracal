#include "runtime/print_list.h"

#include "runtime/runtime.h"
#include "runtime/write_text.h"

namespace runtime {

namespace {

static_assert(listTextBytes > 2 * cellTextBytes, "a list's text holds the longest element with room to gather more");

// The list's text so far, written out whenever the next element might not fit.
class ListText {
public:
    explicit ListText(WriteOutput write) : write(write) {}

    char* room() {
        if (used > listTextBytes - cellTextBytes) {
            flush();
        }
        return text + used;
    }

    void wrote(int length) {
        used += static_cast<unsigned int>(length);
    }

    void word(const char* bytes) {
        wrote(writeWord(bytes, room()));
    }

    void flush() {
        if (used > 0) {
            write(text, used);
        }
        used = 0;
    }

private:
    WriteOutput write;
    unsigned int used = 0;
    char text[listTextBytes];
};

// `format(index, text)` writes the element at `index` and returns its length, at most cellTextBytes.
template <typename Format>
void printList(Size length, bool all, int ending, WriteOutput write, Format format) {
    ListText text(write);
    text.word("[");
    const bool summary = !all && length > listSummaryPast;
    for (Size index = 0; index < length; ++index) {
        if (summary && index == listSummaryEnds) {
            text.word(", ...");
            index = length - listSummaryEnds;
        }
        if (index > 0) {
            text.word(", ");
        }
        text.wrote(format(index, text.room()));
    }
    text.word("]");
    if (summary) {
        text.word(" (");
        text.wrote(writeGroupedDigits(length, text.room()));
        text.word(" elements)");
    }
    if (ending != 0) {
        *text.room() = static_cast<char>(ending);
        text.wrote(1);
    }
    text.flush();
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
    printList(length, all, ending, write, [&](Size index, char* text) {
        const long long value = signedElement(elements, index, elementBytes);
        if (value >= 0) {
            return writeDigits(static_cast<unsigned long long>(value), text);
        }
        text[0] = '-';
        return 1 + writeDigits(0 - static_cast<unsigned long long>(value), text + 1);
    });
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
