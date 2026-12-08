#pragma once

// Writing text a piece at a time, each returning how many bytes it wrote. No includes: freestanding.

namespace runtime {

// The whole number's digits, most significant first; at most 20.
inline int writeDigits(unsigned long long number, char* text) {
    char reversed[20];
    int count = 0;
    do {
        reversed[count++] = static_cast<char>('0' + number % 10);
        number /= 10;
    } while (number != 0);
    for (int index = 0; index < count; ++index) {
        text[index] = reversed[count - 1 - index];
    }
    return count;
}

inline int writeWord(const char* word, char* text) {
    int length = 0;
    while (word[length] != '\0') {
        text[length] = word[length];
        ++length;
    }
    return length;
}

inline int writeNotFinite(bool isNan, bool negative, char* text) {
    if (isNan) {
        return writeWord("nan", text);
    }
    return writeWord(negative ? "-inf" : "inf", text);
}

inline int writeRepeated(char character, int count, char* text) {
    for (int index = 0; index < count; ++index) {
        text[index] = character;
    }
    return count;
}

} // namespace runtime
