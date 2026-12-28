#include "test.h"

#include "build_helpers.h"
#include "runtime/runtime.h"
#include "tests/nearest_maths.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <string>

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
