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

// The same with a minus sign if negative; the size is taken unsigned, so the lowest i64's fits.
inline int writeSigned(long long number, char* text) {
    if (number >= 0) {
        return writeDigits(static_cast<unsigned long long>(number), text);
    }
    text[0] = '-';
    return 1 + writeDigits(0 - static_cast<unsigned long long>(number), text + 1);
}

// The most a grouped number takes: 20 digits and 6 commas.
inline constexpr int groupedDigitsMost = 26;

// The whole number's digits in groups of three, as "9,997", for counts people read; at most groupedDigitsMost.
inline int writeGroupedDigits(unsigned long long number, char* text) {
    char reversed[groupedDigitsMost];
    int count = 0;
    int digits = 0;
    do {
        if (digits > 0 && digits % 3 == 0) {
            reversed[count++] = ',';
        }
        reversed[count++] = static_cast<char>('0' + number % 10);
        number /= 10;
        ++digits;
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

// The `length` bytes at `text` pushed right to `width`, spaces before them; the whole length.
inline int pushRight(int length, int width, char* text) {
    if (length >= width) {
        return length;
    }
    const int spaces = width - length;
    for (int index = length - 1; index >= 0; --index) {
        text[index + spaces] = text[index];
    }
    writeRepeated(' ', spaces, text);
    return width;
}

} // namespace runtime
