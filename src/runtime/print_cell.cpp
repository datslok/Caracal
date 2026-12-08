#include "runtime/decimal_bits.h"
#include "runtime/runtime.h"
#include "runtime/write_text.h"

/*
 * `print`'s options (docs/design/numbers.md): a decimal with a set number of digits after the point, and any value
 * pushed right to a width. The digits come from the exact value as a big whole number, so they are rounded once;
 * rounding the shortest digits again could be wrong. The work grows with the number's size and the digits asked for:
 * an everyday number with two decimals takes two or three limbs.
 */

namespace runtime {

namespace {

// Limbs of 32 bits, the lowest first, none of them zero at the top; zero has none.
struct BigWhole {
    // The most needed: an f64's 53 bits times 10^mostDecimals, 3621 bits, with room to spare.
    static constexpr int mostLimbs = 120;
    unsigned int limbs[mostLimbs];
    int count = 0;
};

constexpr int limbBits = 32;
constexpr unsigned int billion = 1'000'000'000;
constexpr int billionDigits = 9;

BigWhole bigWhole(Bits value) {
    BigWhole number;
    for (; value != 0; value >>= limbBits) {
        number.limbs[number.count++] = static_cast<unsigned int>(value);
    }
    return number;
}

void multiplyAdd(BigWhole& number, unsigned int factor, unsigned int added) {
    Bits carry = added;
    for (int index = 0; index < number.count; ++index) {
        carry += static_cast<Bits>(number.limbs[index]) * factor;
        number.limbs[index] = static_cast<unsigned int>(carry);
        carry >>= limbBits;
    }
    if (carry != 0) {
        number.limbs[number.count++] = static_cast<unsigned int>(carry);
    }
}

// Divides by a billion in place and returns the remainder, the number's lowest nine digits.
unsigned int takeNineDigits(BigWhole& number) {
    Bits remainder = 0;
    for (int index = number.count - 1; index >= 0; --index) {
        const Bits part = (remainder << limbBits) | number.limbs[index];
        number.limbs[index] = static_cast<unsigned int>(part / billion);
        remainder = part % billion;
    }
    while (number.count > 0 && number.limbs[number.count - 1] == 0) {
        --number.count;
    }
    return static_cast<unsigned int>(remainder);
}

void timesPowerOfTen(BigWhole& number, int power) {
    for (; power >= billionDigits; power -= billionDigits) {
        multiplyAdd(number, billion, 0);
    }
    for (; power > 0; --power) {
        multiplyAdd(number, 10, 0);
    }
}

void timesPowerOfTwo(BigWhole& number, int power) {
    for (; power >= limbBits - 1; power -= limbBits - 1) {
        multiplyAdd(number, 1U << (limbBits - 1), 0);
    }
    multiplyAdd(number, 1U << power, 0);
}

bool bitAt(const BigWhole& number, int position) {
    const int limb = position / limbBits;
    return limb < number.count && ((number.limbs[limb] >> (position % limbBits)) & 1) != 0;
}

bool anyBitBelow(const BigWhole& number, int position) {
    for (int index = 0; index < number.count && index * limbBits < position; ++index) {
        const int bitsBelow = position - index * limbBits;
        const unsigned int kept = bitsBelow >= limbBits ? ~0U : (1U << bitsBelow) - 1;
        if ((number.limbs[index] & kept) != 0) {
            return true;
        }
    }
    return false;
}

// Divides by 2^power, at least 1, to the nearest whole number, a tie to the even one.
void roundedByPowerOfTwo(BigWhole& number, int power) {
    const bool half = bitAt(number, power - 1);
    const bool more = anyBitBelow(number, power - 1);
    const int limbShift = power / limbBits;
    const int bitShift = power % limbBits;
    const int before = number.count;
    number.count = 0;
    for (int index = limbShift; index < before; ++index) {
        const Bits above = index + 1 < before ? number.limbs[index + 1] : 0;
        const Bits both = (above << limbBits) | number.limbs[index];
        number.limbs[number.count++] = static_cast<unsigned int>(both >> bitShift);
    }
    while (number.count > 0 && number.limbs[number.count - 1] == 0) {
        --number.count;
    }
    if (half && (more || bitAt(number, 0))) {
        multiplyAdd(number, 1, 1);
    }
}

// The number's digits with the point before the last `fraction` of them, at least one digit before it.
int writeWithPoint(BigWhole& number, int fraction, char* text) {
    int length = 0;
    int digits = 0;
    while (number.count > 0 || digits <= fraction) {
        unsigned int nine = takeNineDigits(number);
        for (int index = 0; index < billionDigits; ++index) {
            if (digits == fraction && fraction > 0) {
                text[length++] = '.';
            }
            text[length++] = static_cast<char>('0' + nine % 10);
            nine /= 10;
            ++digits;
        }
    }
    // Written backwards, so the zeros too many are at the end.
    while (digits > fraction + 1 && text[length - 1] == '0') {
        --length;
        --digits;
    }
    for (int left = 0, right = length - 1; left < right; ++left, --right) {
        const char kept = text[left];
        text[left] = text[right];
        text[right] = kept;
    }
    return length;
}

int writeWhole(Bits bits, bool isSigned, char* text) {
    if (!isSigned || (bits & signBit) == 0) {
        return writeDigits(bits, text);
    }
    text[0] = '-';
    return 1 + writeDigits(0 - bits, text + 1);
}

int writeValue(int kind, Bits bits, int decimals, char* text) {
    switch (kind) {
    case signedCell:
        return writeWhole(bits, true, text);
    case unsignedCell:
        return writeWhole(bits, false, text);
    case boolCell:
        return writeWord(bits != 0 ? "true" : "false", text);
    case f32Cell: {
        const float value = __builtin_bit_cast(float, static_cast<unsigned int>(bits));
        return decimals < 0 ? caracalFormatF32(value, text) : caracalFormatFixed(value, decimals, text);
    }
    default:
        return decimals < 0 ? caracalFormatDecimal(decimalOf(bits), text)
                            : caracalFormatFixed(decimalOf(bits), decimals, text);
    }
}

} // namespace

extern "C" {

int caracalFormatFixed(double value, int decimals, char* text) {
    const Bits bits = bitsOf(value);
    const int field = exponentField(bits);
    if (field == exponentField(exponentBits)) {
        // inf, -inf and nan are words, whatever the digits.
        return caracalFormatDecimal(value, text);
    }
    int length = 0;
    if ((bits & signBit) != 0) {
        text[length++] = '-';
    }
    // The value is number 2^exponent.
    constexpr int exponentBias = 1075;
    BigWhole number = bigWhole(field == 0 ? bits & digitBits : (bits & digitBits) | hiddenBit);
    const int exponent = (field == 0 ? 1 : field) - exponentBias;
    if (exponent < 0) {
        timesPowerOfTen(number, decimals);
        roundedByPowerOfTwo(number, -exponent);
        return length + writeWithPoint(number, decimals, text + length);
    }
    timesPowerOfTwo(number, exponent);
    length += writeWithPoint(number, 0, text + length);
    if (decimals > 0) {
        text[length++] = '.';
        length += writeRepeated('0', decimals, text + length);
    }
    return length;
}

int caracalFormatCell(int kind, unsigned long long bits, int decimals, int width, int ending, char* text) {
    int length = writeValue(kind, bits, decimals, text);
    if (length < width) {
        const int spaces = width - length;
        for (int index = length - 1; index >= 0; --index) {
            text[index + spaces] = text[index];
        }
        writeRepeated(' ', spaces, text);
        length = width;
    }
    if (ending != 0) {
        text[length++] = static_cast<char>(ending);
    }
    return length;
}
}

} // namespace runtime
