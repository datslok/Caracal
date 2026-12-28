#include "test.h"

#include "build_helpers.h"
#include "runtime/runtime.h"
#include "runtime/small_power.h"
#include "tests/nearest_maths.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <random>
#include <string>
#include <vector>

// Powers, sines and cosines against the nearest answers, worked out exactly by tools/generate_nearest_maths.py, bit for
// bit (docs/design/powers.md, "correctly rounded"). The compiler's own build of the runtime first, which works out
// written numbers, then a program's.

namespace {

template <typename Decimal>
bool sameNumber(Decimal a, Decimal b) {
    return a == b && std::signbit(a) == std::signbit(b);
}

// Holds the function to every row, showing the first few that miss.
template <typename Rows, typename Function>
void checkNearest(const std::string& name, const Rows& rows, Function function) {
    std::size_t misses = 0;
    for (const auto& row : rows) {
        const auto actual = function(row.x, row.y);
        if (sameNumber(actual, row.answer)) {
            continue;
        }
        if (++misses <= 3) {
            CHECK_EQUAL(std::format("{} of {} and {}: {}", name, row.x, row.y, actual),
                        std::format("{} of {} and {}: {}", name, row.x, row.y, row.answer));
        }
    }
    CHECK_EQUAL(std::format("{} of {} missed", misses, rows.size()), std::format("0 of {} missed", rows.size()));
}

// The power as `x^k` with a whole k goes, where the exponent is whole; else the plain one.
template <typename Decimal>
Decimal powerByWhole(Decimal x, Decimal y, Decimal (*whole)(Decimal, long long), Decimal (*power)(Decimal, Decimal)) {
    const bool isWhole = std::fabs(y) < 0x1p62 && std::trunc(y) == y;
    return isWhole ? whole(x, static_cast<long long>(y)) : power(x, y);
}

// The special numbers, then everyday ones, whole ones, whose powers are often exact or exactly a middle, and any bits.
template <typename Decimal, typename Bits>
std::vector<Decimal> basesOfEveryKind() {
    using Limits = std::numeric_limits<Decimal>;
    constexpr int ofEachKind = 2000;
    std::mt19937_64 random(20261228);
    std::vector<Decimal> bases = {0, 1, 2, Limits::infinity(), Limits::quiet_NaN(), Limits::max(), Limits::min()};
    bases.push_back(Limits::denorm_min());
    for (int i = 0; i < ofEachKind; ++i) {
        const double share = static_cast<double>(random() >> 11) * 0x1p-53;
        bases.push_back(static_cast<Decimal>(share * 10));
        bases.push_back(static_cast<Decimal>(random() % (2ULL << (random() % 20))));
        bases.push_back(std::bit_cast<Decimal>(static_cast<Bits>(random())));
    }
    return bases;
}

// Every whole power from -140 to 140, past where our own small ones end, against the general power, which the rows
// above hold to the nearest.
template <typename Decimal, typename Bits>
void checkWholePowers(Decimal (*whole)(Decimal, long long), Decimal (*power)(Decimal, Decimal)) {
    const std::vector<Decimal> bases = basesOfEveryKind<Decimal, Bits>();
    int misses = 0;
    const auto check = [&](Decimal x, long long exponent) {
        const Decimal actual = whole(x, exponent);
        const Decimal expected = power(x, static_cast<Decimal>(exponent));
        const bool bothNan = std::isnan(actual) && std::isnan(expected);
        if (!bothNan && !sameNumber(actual, expected) && ++misses <= 3) {
            CHECK_EQUAL(std::format("{:a}^{} = {:a}", x, exponent, actual),
                        std::format("{:a}^{} = {:a}", x, exponent, expected));
        }
    };
    for (long long exponent = -140; exponent <= 140; ++exponent) {
        for (const Decimal base : bases) {
            check(base, exponent);
            check(-base, exponent);
        }
    }
    CHECK_EQUAL(misses, 0);
}

// A list in Caracal of one number of each row that can be written: an infinity or a tiny subnormal has rows above.
template <typename Rows, typename Number>
std::string listOf(const Rows& rows, Number number) {
    std::string text;
    for (std::size_t i = 0; i < rows.size(); i += 4) {
        if (std::isnormal(rows[i].answer)) {
            text += std::format("{}{}", text.empty() ? "" : ", ", number(rows[i]));
        }
    }
    return "[" + text + "]";
}

// A program working out every fourth row and printing how many miss, `work` its line's formula.
template <typename Rows>
std::string missesProgram(const Rows& rows, const std::string& type, const std::string& work) {
    std::string program = std::format("xs: List[{}] = {}\n", type, listOf(rows, [](const auto& row) { return row.x; }));
    program += std::format("ys: List[{}] = {}\n", type, listOf(rows, [](const auto& row) { return row.y; }));
    program += std::format("zs: List[{}] = {}\n", type, listOf(rows, [](const auto& row) { return row.answer; }));
    return program + "misses := 0\nfor i in 0 ..< xs.len() do\n    if " + work +
           " != zs[i] then misses += 1\nprint(misses)\n";
}

void checkProgramMissesNone(const std::string& name, const std::string& source) {
    const ProgramRun run = buildAndRun(name, source);
    CHECK_EQUAL(run.output, "0\n");
    CHECK_EQUAL(run.errors, "");
}

} // namespace

TEST(powersAreTheNearest) {
    checkNearest("the power", powerAnswers, runtime::caracalPower);
    checkNearest("the whole power", powerAnswers, [](double x, double y) {
        return powerByWhole(x, y, runtime::caracalPowerWhole, runtime::caracalPower);
    });
}

TEST(powersOfF32sAreTheNearest) {
    checkNearest("the f32 power", powerAnswersF32, runtime::caracalPowerF32);
    checkNearest("the whole f32 power", powerAnswersF32, [](float x, float y) {
        return powerByWhole(x, y, runtime::caracalPowerWholeF32, runtime::caracalPowerF32);
    });
}

TEST(wholePowersEqualTheGeneralOnes) {
    checkWholePowers<double, std::uint64_t>(runtime::caracalPowerWhole, runtime::caracalPower);
    checkWholePowers<float, std::uint32_t>(runtime::caracalPowerWholeF32, runtime::caracalPowerF32);
}

// Every f32 from 1 to 2 whose power, up to 128, one f64 alone rounds wrongly: 14 of a billion, found by a search
// (docs/research/SMALL_POWERS.md), so no number drawn at random would meet one.
TEST(theWholeF32PowersClosestToAMiddleAreTheNearest) {
    struct Hard {
        float base;
        int exponent;
    };
    constexpr Hard hardest[] = {{0x1.8e15fp+0f, 34},    {0x1.a8084ep+0f, -50}, {0x1.09e2a8p+0f, -57},
                                {0x1.869878p+0f, -59},  {0x1.9c577ap+0f, 60},  {0x1.d0b01p+0f, -65},
                                {0x1.ecc722p+0f, 79},   {0x1.b74b5ap+0f, -83}, {0x1.9777fcp+0f, -101},
                                {0x1.1d6bfp+0f, -111},  {0x1.b2725ep+0f, 115}, {0x1.09603cp+0f, -116},
                                {0x1.087564p+0f, -120}, {0x1.c5787ep+0f, -122}};
    for (const auto [base, exponent] : hardest) {
        CHECK_EQUAL(runtime::caracalPowerWholeF32(base, exponent),
                    runtime::caracalPowerF32(base, static_cast<float>(exponent)));
    }
}

// What makes them quick, held without a clock: everyday numbers never need the general power, and an exact middle,
// 208065 cubed, does.
TEST(smallPowersNeedNoGeneralPower) {
    int asked = 0;
    for (const double x : basesOfEveryKind<double, std::uint64_t>()) {
        const bool everyday = x > 0.001 && x < 10 && std::trunc(x) != x;
        double power = 0;
        float powerF32 = 0;
        for (const unsigned long long exponent : {3, 5, 6}) {
            asked += everyday && !runtime::smallPower(x, exponent, false, &power);
            asked += everyday && !runtime::smallPower(x, exponent, true, &power);
        }
        asked += everyday && !runtime::smallPower(static_cast<float>(x), 3, false, &powerF32);
    }
    CHECK_EQUAL(asked, 0);
    double power = 0;
    CHECK(!runtime::smallPower(208065.0, 3, false, &power));
    CHECK(!runtime::smallPower(1.5, 9, false, &power));
    CHECK(!runtime::smallPower(1.5, 7, true, &power));
}

TEST(sinesAndCosinesAreTheNearest) {
    checkNearest("the sine", sineAnswers, [](double x, double) { return runtime::caracalSine(x); });
    checkNearest("the cosine", cosineAnswers, [](double x, double) { return runtime::caracalCosine(x); });
    checkNearest("the f32 sine", sineAnswersF32, [](float x, float) { return runtime::caracalSineF32(x); });
    checkNearest("the f32 cosine", cosineAnswersF32, [](float x, float) { return runtime::caracalCosineF32(x); });
}

TEST(aProgramsPowersAreTheNearest) {
    checkProgramMissesNone("nearestPowers", missesProgram(powerAnswers, "f64", "xs[i]^ys[i]"));
}

TEST(aProgramsF32PowersAreTheNearest) {
    checkProgramMissesNone("nearestPowersF32", missesProgram(powerAnswersF32, "f32", "xs[i]^ys[i]"));
}

TEST(aProgramsSinesAndCosinesAreTheNearest) {
    checkProgramMissesNone("nearestSines", missesProgram(sineAnswers, "f64", "sin(xs[i])"));
    checkProgramMissesNone("nearestCosines", missesProgram(cosineAnswers, "f64", "cos(xs[i])"));
}

// A program's f32 power that is exactly the middle between two, and the sine of a tiny angle, which is the angle: both
// missed before Dec 28 2026 (docs/research/POWERS.md).
TEST(aMiddleAndATinyAngleAreTheNearest) {
    const ProgramRun run = buildAndRun("middleAndTiny", R"(x: f32 = 72361
print(x^1.5)
a := 1.3774753160680553e-307
print(sin(a) == a)
)");
    CHECK_EQUAL(run.output, "19465108.0\ntrue\n");
}

// Not a last digit but plainly wrong before Dec 28 2026: -inf, and a small number for 0 (docs/research/POWERS.md).
TEST(aHugeExponentGivesInfinityOrZero) {
    const ProgramRun run = buildAndRun("hugeExponents", R"(x := 2.5
y := 1e30
print(x^y)
print(x^-y)
print(2.5^1e30)
print(0.3^1e200)
k := 9000000000000000000
print(x^k)
print(x^(-k))
)");
    CHECK_EQUAL(run.output, "inf\n0.0\ninf\n0.0\ninf\n0.0\n");
}
