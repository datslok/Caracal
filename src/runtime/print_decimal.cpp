#include "runtime/decimal_bits.h"
#include "runtime/powers_of_ten.h"
#include "runtime/runtime.h"

/*
 * Printing a decimal: Schubfach's shortest digits (Giulietti, "The Schubfach way to render doubles", 2020), written
 * from the paper's figures 7 and 9, then laid out as docs/design/numbers.md decides. The table and its logarithm
 * constants come from tools/generate_powers_of_ten.py (docs/architecture/runtime.md).
 */

namespace runtime {

namespace {

using Wide = unsigned __int128;

/*
 * A binary decimal type's sizes. Its value is c 2^q: c is the digit bits under a hidden bit, q of a normal number is
 * the exponent field less the bias, and the subnormals' q is the smallest. An f32 takes the same steps as an f64, on
 * the f64's table: its exponents lie inside the f64's, and every f32 is checked by the slow suite every_f32.
 */
struct BinaryFormat {
    int digitBitCount;
    int exponentFieldBits;
    int exponentBias;
    // Plain digits while at most this many stand before the point, an exponent past it (the user's choices,
    // docs/design/numbers.md): where the type's whole numbers stop being exact, 2^53 and 2^24.
    int mostDigitsBeforePoint;

    Bits hiddenBit() const {
        return Bits{1} << digitBitCount;
    }
    int smallestBinaryExponent() const {
        return 1 - exponentBias;
    }
    int largestExponentField() const {
        return (1 << exponentFieldBits) - 1;
    }
};

constexpr BinaryFormat f64Format = {
    .digitBitCount = 52, .exponentFieldBits = 11, .exponentBias = 1075, .mostDigitsBeforePoint = 16};
constexpr BinaryFormat f32Format = {
    .digitBitCount = 23, .exponentFieldBits = 8, .exponentBias = 150, .mostDigitsBeforePoint = 8};

// Plain digits down to 0.0001, as Python's repr; an exponent below (the user's choice, docs/design/numbers.md).
constexpr int mostZerosAfterPoint = 3;

// floor(log10(2^q)), floor(log10(3/4 2^q)) and floor(log2(10^e)), exact over a double's exponents (checked by the
// generator). The shifts of negative numbers round down, as C++20 defines.
int floorLog10OfPowerOf2(int q) {
    return static_cast<int>((q * log10Of2) >> log10Shift);
}

int floorLog10OfThreeQuartersPowerOf2(int q) {
    return static_cast<int>((q * log10Of2 + log10OfThreeQuarters) >> log10Shift);
}

int floorLog2OfPowerOf10(int e) {
    return static_cast<int>((e * log2Of10) >> log2Shift);
}

/*
 * cp g / 2^127 rounded to odd, as the paper's r_o' works it out (figure 8, section 9.9): with g = high 2^63 + low,
 * the floor of cp high / 2^64 + cp low / 2^127, the lowest bit set if the bits kept below it aren't all zero. The
 * lowest bits of cp low are left out on purpose: g is 10^-k rounded up, and the proof counts on that excess being
 * dropped. Worked out exactly instead, a boundary that is exact would look inexact and be let in.
 */
Bits roundToOdd(const ScaledPowerOfTen& g, Bits cp) {
    constexpr Bits low63 = (Bits{1} << 63) - 1;
    const Bits lowHigh = static_cast<Bits>((static_cast<Wide>(cp) * g.low) >> 64);
    const Wide highProduct = static_cast<Wide>(cp) * g.high;
    const Bits middle = (static_cast<Bits>(highProduct) >> 1) + lowHigh;
    const Bits floor = static_cast<Bits>(highProduct >> 64) + (middle >> 63);
    return floor | static_cast<Bits>((middle & low63) != 0);
}

/*
 * The paper's figure 7 for v = c 2^q. Every decimal in the rounding interval R_v reads back to v; it is closed when
 * c is even, as reading rounds halves to even. Its ends and v are scaled by 10^-k (and 4, so halves and quarters
 * stay whole) into vbl, vbr and vb, so the candidates are s 10^k and (s + 1) 10^k, or, one digit shorter, the
 * multiples of 10 around s.
 */
ShortestDecimal nearestShortest(Bits c, int q, const BinaryFormat& format) {
    const Bits outside = c & 1;
    const Bits cb = c << 2;
    const Bits cbr = cb + 2;
    Bits cbl = cb - 2;
    int k = floorLog10OfPowerOf2(q);
    // At a power of two the gap below is half the gap above, so the interval's lower end is nearer.
    if (c == format.hiddenBit() && q != format.smallestBinaryExponent()) {
        cbl = cb - 1;
        k = floorLog10OfThreeQuartersPowerOf2(q);
    }
    const int h = q + floorLog2OfPowerOf10(-k) + 2;
    const ScaledPowerOfTen& g = scaledPowersOfTen[-k - smallestTabledPower];
    const Bits vb = roundToOdd(g, cb << h);
    const Bits vbl = roundToOdd(g, cbl << h) + outside;
    const Bits vbr = roundToOdd(g, cbr << h) - outside;
    const Bits s = vb >> 2;

    // One digit shorter. The paper's Java tries it from three digits on, as Java prints at least two; the shortest
    // wanted here, as Python's and C++'s, it is tried from two (only the smallest subnormals have fewer than 17).
    if (s >= 10) {
        const Bits below = s / 10 * 10;
        const Bits above = below + 10;
        const bool belowIn = vbl <= below << 2;
        const bool aboveIn = above << 2 <= vbr;
        if (belowIn != aboveIn) {
            return {.digits = belowIn ? below : above, .exponent = k};
        }
    }
    const Bits t = s + 1;
    const bool sIn = vbl <= s << 2;
    const bool tIn = t << 2 <= vbr;
    if (sIn != tIn) {
        return {.digits = sIn ? s : t, .exponent = k};
    }
    // Both read back: the nearer, and on a tie the even one.
    const long long fromMiddle = static_cast<long long>(vb - ((s + t) << 1));
    const bool takeT = fromMiddle > 0 || (fromMiddle == 0 && (s & 1) != 0);
    return {.digits = takeT ? t : s, .exponent = k};
}

ShortestDecimal withoutTrailingZeros(ShortestDecimal decimal) {
    while (decimal.digits % 10 == 0) {
        decimal.digits /= 10;
        ++decimal.exponent;
    }
    return decimal;
}

// Writes the whole number's digits, most significant first; returns how many.
int writeDigits(Bits number, char* text) {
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

int writeWord(const char* word, char* text) {
    int length = 0;
    while (word[length] != '\0') {
        text[length] = word[length];
        ++length;
    }
    return length;
}

int writeRepeated(char character, int count, char* text) {
    for (int index = 0; index < count; ++index) {
        text[index] = character;
    }
    return count;
}

// `1.5e300`, `1e-5`: the first digit, the rest after a point, the exponent with no plus and no padding.
int writeWithExponent(const char* digits, int count, int point, char* text) {
    int length = 0;
    text[length++] = digits[0];
    if (count > 1) {
        text[length++] = '.';
        for (int index = 1; index < count; ++index) {
            text[length++] = digits[index];
        }
    }
    text[length++] = 'e';
    const int exponent = point - 1;
    if (exponent < 0) {
        text[length++] = '-';
    }
    return length + writeDigits(static_cast<Bits>(exponent < 0 ? -exponent : exponent), text + length);
}

// `0.0001`, `123.25`, `100.0`: plain digits, a whole number keeping its `.0`.
int writePlain(const char* digits, int count, int point, char* text) {
    int length = 0;
    if (point <= 0) {
        length += writeWord("0.", text);
        length += writeRepeated('0', -point, text + length);
        for (int index = 0; index < count; ++index) {
            text[length++] = digits[index];
        }
        return length;
    }
    for (int index = 0; index < count; ++index) {
        if (index == point) {
            text[length++] = '.';
        }
        text[length++] = digits[index];
    }
    if (point >= count) {
        length += writeRepeated('0', point - count, text + length);
        length += writeWord(".0", text + length);
    }
    return length;
}

// The shortest digits of a positive, finite number, from its exponent field and digit bits.
ShortestDecimal shortestOf(int field, Bits storedDigits, const BinaryFormat& format) {
    if (field == 0) {
        return withoutTrailingZeros(nearestShortest(storedDigits, format.smallestBinaryExponent(), format));
    }
    const Bits c = storedDigits | format.hiddenBit();
    const int q = field - format.exponentBias;
    // A whole number below 2^53 (2^24 for an f32) is its own shortest digits (the paper's section 8.3).
    if (q < 0 && q > -format.digitBitCount - 1) {
        const Bits whole = c >> -q;
        if (whole << -q == c) {
            return withoutTrailingZeros({.digits = whole, .exponent = 0});
        }
    }
    return withoutTrailingZeros(nearestShortest(c, q, format));
}

// The number held in bits, as `print` shows it (docs/design/numbers.md); its length.
int formatDecimal(Bits bits, const BinaryFormat& format, char* text) {
    const Bits storedDigits = bits & (format.hiddenBit() - 1);
    const int field = static_cast<int>((bits >> format.digitBitCount) & format.largestExponentField());
    const bool negative = ((bits >> (format.digitBitCount + format.exponentFieldBits)) & 1) != 0;
    if (field == format.largestExponentField()) {
        if (storedDigits != 0) {
            return writeWord("nan", text);
        }
        return writeWord(negative ? "-inf" : "inf", text);
    }
    int length = 0;
    if (negative) {
        text[length++] = '-';
    }
    if (field == 0 && storedDigits == 0) {
        return length + writeWord("0.0", text + length);
    }
    const ShortestDecimal decimal = shortestOf(field, storedDigits, format);
    char digits[20];
    const int count = writeDigits(decimal.digits, digits);
    // How many digits stand before the point: 1 for 1.5, 0 for 0.15, -2 for 0.0015.
    const int point = count + decimal.exponent;
    if (point > format.mostDigitsBeforePoint || point < -mostZerosAfterPoint) {
        return length + writeWithExponent(digits, count, point, text + length);
    }
    return length + writePlain(digits, count, point, text + length);
}

} // namespace

ShortestDecimal shortestDecimal(double positive) {
    const Bits bits = bitsOf(positive);
    return shortestOf(exponentField(bits), bits & digitBits, f64Format);
}

ShortestDecimal shortestDecimal(float positive) {
    const Bits bits = __builtin_bit_cast(unsigned int, positive);
    return shortestOf(static_cast<int>(bits >> f32Format.digitBitCount), bits & (f32Format.hiddenBit() - 1), f32Format);
}

extern "C" {

int caracalFormatDecimal(double value, char* text) {
    return formatDecimal(bitsOf(value), f64Format, text);
}

int caracalFormatF32(float value, char* text) {
    return formatDecimal(__builtin_bit_cast(unsigned int, value), f32Format, text);
}
}

} // namespace runtime
