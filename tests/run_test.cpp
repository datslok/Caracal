#include "test.h"

#include "build_helpers.h"

#include <string>

// Programs built and run, each at -O0 and -O2 (build_helpers.h): what lowering makes of the checked program
// (docs/architecture/compiling.md). A run-time error's shape, stream and exit code: docs/design/errors.md.

TEST(variablesHoldAndChange) {
    const ProgramRun run = buildAndRun("variables", R"(x := 7
y := x * 6
print(y)
y -= 2
print(y)
print(-x)
print(x - y)
)");
    CHECK_EQUAL(run.output, "42\n40\n-7\n-33\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Python's `//` and `%`: rounding down, the remainder taking the divisor's sign (docs/design/numbers.md).
TEST(floorDivisionAndRemainderRoundDown) {
    const ProgramRun run = buildAndRun("floorDivision", R"(a := -7
b := 2
print(a // b)
print(a % b)
c := 7
d := -2
print(c // d)
print(c % d)
print(c // b)
print(c % b)
print(a // d)
print(a % d)
e := 6
print(e // b)
print(e % b)
print(a % c)
)");
    CHECK_EQUAL(run.output, "-4\n1\n-4\n-1\n3\n1\n3\n-1\n3\n0\n0\n");
}

// The printed form (the user's choices, docs/design/numbers.md): the shortest digits, `.0` kept, Python's limits for
// an exponent written short, `inf` and `nan` as words, which are also names.
TEST(decimalsPrintInTheirDecidedForm) {
    const std::string computed = R"(print(2.5)
print(6 / 2)
print(0.1 + 0.2)
a := 0.1
b := 0.2
print(a + b)
big := 1e15
print(big)
print(big * 10.0)
print(6.674e-11)
print(-0.0)
)";
    const std::string words = R"(z := 0.0
print(1.0 / z)
print(-1.0 / z)
print(z / z)
print(inf)
print(nan)
print(1 / 3)
)";
    const ProgramRun run = buildAndRun("printDecimals", computed + words + "print(-\U0000221E)\n");
    const std::string digits = "2.5\n3.0\n0.30000000000000004\n0.30000000000000004\n1000000000000000.0\n1e16\n";
    const std::string small = "6.674e-11\n-0.0\n";
    const std::string printedWords = "inf\n-inf\nnan\ninf\nnan\n0.3333333333333333\n-inf\n";
    CHECK_EQUAL(run.output, digits + small + printedWords);
    CHECK_EQUAL(run.exitCode, 0);
}

// `inf` and `nan` are names for decimals, taking the type they meet as a written decimal does.
TEST(infAndNanAreDecimals) {
    const ProgramRun run = buildAndRun("infAndNan", R"(x := inf
if x > 1e308 then
    print(1)
y := nan
if y != y and not (y < 0.0) then
    print(2)
if -inf < 0 then
    print(3)
small: f64 = -inf
if small + 1.0 == small then
    print(4)
)");
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Python's `//` and `%` on decimals, from the runtime's C++ (docs/architecture/runtime.md); a decimal zero divisor
// gives inf or nan. Checked by comparing, until decimals print.
TEST(decimalFloorDivisionAndRemainderRoundDown) {
    const ProgramRun run = buildAndRun("decimalFloorDivision", R"(a := -7.5
b := 2.0
if a // b == -4.0 then
    print(1)
if a % b == 0.5 then
    print(2)
if 7.5 // -2.0 == -4.0 and 7.5 % -2.0 == -0.5 then
    print(3)
z := 0.0
if a // z == a / z then
    print(4)
r := a % z
if r != r then
    print(5)
if 1.0 // 0.1 == 9.0 and 1.0 % 0.1 == 0.09999999999999995 then
    print(6)
)");
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n6\n");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(theSmallestWholeNumberRemainderByMinusOneIsZero) {
    const ProgramRun run = buildAndRun("smallestRemainder", R"(smallest := -9223372036854775807 - 1
minusOne := -1
print(smallest % minusOne)
)");
    CHECK_EQUAL(run.output, "0\n");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(ifElifElseTakesOneBranch) {
    const ProgramRun run = buildAndRun("ifElifElse", R"(sign(n: i64) -> i64 :=
    if n < 0 then
        return -1
    elif n == 0 then
        return 0
    else
        return 1
print(sign(-5))
print(sign(0))
print(sign(8))
count := 3
if count > 1 then
    print(100)
if count > 5 then
    print(200)
)");
    CHECK_EQUAL(run.output, "-1\n0\n1\n100\n");
}

// A name defined in every branch lives on after the `if` as one variable (docs/design/syntax.md).
TEST(aNameDefinedInEveryBranchLivesOn) {
    const ProgramRun run = buildAndRun("everyBranch", R"(total := 2
if total > 3 then
    dt := 1
elif total > 1 then
    dt := 2
else
    dt := 3
print(dt)
)");
    CHECK_EQUAL(run.output, "2\n");
}

TEST(whileLoopsBreakAndContinue) {
    const ProgramRun run = buildAndRun("whileLoops", R"(n := 0
while n < 10 do
    n += 1
    if n % 2 == 0 then
        continue
    if n > 7 then
        break
    print(n)
print(n)
)");
    CHECK_EQUAL(run.output, "1\n3\n5\n7\n9\n");
}

TEST(forLoopsCountOverRanges) {
    const ProgramRun run =
        buildAndRun("forLoops", R"(for i in 1 .. 3 do
    print(i)
for i in 0 ..< 2 do
    print(i)
for i in 5 .. 4 do
    print(i)
for i in 3 ..< 3 do
    print(i)
for i in 0 ..< 10 do
    if i == 1 then
        continue
    if i == 3 then
        break
    print(i)
)",
                    {"empty-interval: this interval is empty", "empty-interval: this interval is empty"});
    CHECK_EQUAL(run.output, "1\n2\n3\n0\n1\n0\n2\n");
}

// `_` repeats without a variable (docs/design/names.md): one loop inside another, over a range, left early, and in a
// function, whose first local is its parameter.
TEST(forLoopsMayIgnoreTheirNumber) {
    const ProgramRun run = buildAndRun("forIgnored", R"(count := 100
for _ in 0 ..< 3 do
    for _ in 1 .. 2 do
        count += 1
print(count)
for _ in 10 .. 0 by -5 do count += 10
print(count)
for _ in 0 ..< 9 do
    count += 1
    if count == 138 then break
print(count)
power(x: i64, times: i64) :=
    result := 1
    for _ in 0 ..< times do result *= x
    return result
print(power(3, 4))
)");
    CHECK_EQUAL(run.output, "106\n136\n138\n81\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// The last round of `..` must not step past the end: one more would overflow (docs/research/LOWERING.md).
TEST(aForLoopEndingAtTheLargestWholeNumberStops) {
    const ProgramRun run = buildAndRun("forToLargest", R"(largest := 9223372036854775807
for i in largest - 1 .. largest do
    print(i)
)");
    CHECK_EQUAL(run.output, "9223372036854775806\n9223372036854775807\n");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(functionsCallAndRecurse) {
    const ProgramRun run = buildAndRun("functions", R"(fib(n: i64) -> i64 :=
    if n < 2 then
        return n
    return fib(n - 1) + fib(n - 2)
greet(times: i64) :=
    for i in 1 .. times do
        print(i)
    return
    print(99)
add(a: i64, b: i64) := a + b
print(fib(20))
greet(2)
print(add(40, 2))
)");
    CHECK_EQUAL(run.output, "6765\n1\n2\n42\n");
}

// Named arguments in any order reach their parameters, worked out left to right as written (docs/design/functions.md).
TEST(namedArgumentsReachTheirParametersInWrittenOrder) {
    const ProgramRun run = buildAndRun("namedArguments", R"(tell(x: i64) -> i64 :=
    print(x)
    return x
digits(a: i64, b: i64, c) := 100 * a + 10 * b + c
print(digits(1, c = tell(3), b = tell(2)))
print(digits(c = 2, a = 1, b = 3))
)");
    CHECK_EQUAL(run.output, "3\n2\n123\n132\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Named arguments out of order pick their copy by their parameters, not by where they are written: a call that
// paused for the written order's copy once found its own unchecked and gave nothing.
TEST(namedArgumentsOutOfOrderPickTheirCopy) {
    const ProgramRun run = buildAndRun("namedCopy", R"(ratio(a, b) := a / b
whole(x: i64) := x
first(a, b) := whole(a)
print(ratio(b = 2.0, a = 1))
print(first(b = 2.5, a = 7))
)");
    CHECK_EQUAL(run.output, "0.5\n7\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A left-out argument takes its default, which may use the parameters to its left; an untyped one takes its value's
// type, as if the caller had written it (docs/design/functions.md).
TEST(defaultsFillInLeftOutArguments) {
    const ProgramRun run =
        buildAndRun("defaults", R"(simulate(steps: i64, dt: f64 = 0.5, damping: f64 = 0.0) := steps * dt - damping
rectangle(width, height = width) := width * height
step(x, dt = 0.5) := x + dt
ratio(x: f64, over: f64 = 2) := x / over
print(ratio(3.0))
print(simulate(10))
print(simulate(10, damping = 1.0))
print(simulate(10, 0.25))
print(rectangle(3))
print(rectangle(2.5))
print(step(1.0))
print(step(1, 2))
)");
    CHECK_EQUAL(run.output, "1.5\n5.0\n4.0\n2.5\n9\n6.25\n1.5\n3\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// Each call works its defaults out anew, after the arguments it was given, left to right (docs/design/functions.md).
TEST(defaultsAreWorkedOutAtEachCall) {
    const ProgramRun run = buildAndRun("defaultsPerCall", R"(tell(x: i64) -> i64 :=
    print(x)
    return x
digits(a, b = tell(a + 1), c = tell(b + 1)) := 100 * a + 10 * b + c
print(digits(1))
print(digits(1, c = tell(9)))
print(digits(4, 5))
)");
    CHECK_EQUAL(run.output, "2\n3\n123\n9\n2\n129\n6\n456\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A default may call a function whose return type is left out: defaults are checked before any body, so its type is
// worked out at the calls. Before, the compiler stopped on it.
TEST(aDefaultMayCallAFunctionWithItsReturnTypeLeftOut) {
    const ProgramRun run = buildAndRun("defaultCallsUntyped", R"(start() := 5
next(x = start()) := x + 1
print(next(), next(1))
)");
    CHECK_EQUAL(run.output, "6 2\n");
    CHECK_EQUAL(run.errors, "");
}

// Such a default giving nothing is told once, at the call leaving it out.
TEST(aDefaultCallingAFunctionGivingNothingIsTold) {
    const ProgramRun run = buildAndRun("defaultCallsNothing", R"(nothing() := print(1)
next(x: i64 = nothing()) := x + 1
print(next())
)",
                                       {"no-value: this call gives no value"});
    CHECK_EQUAL(run.output, "(not built)");
}

// A default giving nothing to a parameter taking an interface is told once: before, twice at one place.
TEST(aDefaultGivingNothingToAnInterfaceIsToldOnce) {
    const ProgramRun run = buildAndRun("defaultNothingToInterface", R"(Shows := interface
    show(self) -> i64
shown(x: Shows = print(1)) := x.show()
)",
                                       {"no-value: this call gives no value"});
    CHECK_EQUAL(run.output, "(not built)");
}

// A function leaving out its own default calls itself through the filling in.
TEST(defaultsFillInRecursiveCalls) {
    const ProgramRun run = buildAndRun("defaultsRecursive", R"(depth(n: i64, unit: i64 = 1) -> i64 :=
    if n == 0 then
        return 0
    return unit + depth(n - 1)
count(n, unit = 1) -> i64 :=
    if n == 0 then
        return 0
    return unit + count(n - 1)
steps(n, unit = 1) :=
    if n == 0 then
        return 0
    return unit + steps(n - 1)
print(depth(5))
print(count(4))
print(steps(3))
)");
    CHECK_EQUAL(run.output, "5\n4\n3\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A default stopping the program does so at its own place, as if the caller had written it there: the call stack
// shows no frame for the filling in.
TEST(aDefaultsRunTimeErrorShowsNoFillingIn) {
    const ProgramRun run = buildAndRun("defaultError", R"(grow(x: i64, big: i64 = x * 1000000000000) -> i64 := big
update(x: i64) -> i64 := grow(x) + 1
print(update(10000000))
)");
    CHECK_EQUAL(run.errors, textLines({"error at run time: 10000000 * 1000000000000 doesn't fit in i64",
                                       " --> program.car:1:27 in update", "called from program.car:3:7"}));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// A parameter with no type: each call runs the copy made for its argument types.
TEST(untypedParametersRunPerArgumentTypes) {
    const ProgramRun run = buildAndRun("untypedParameters", R"(double(x) := 2 * x
small: u8 = 100
print(double(3))
print(double(2.5))
print(double(small))
)");
    CHECK_EQUAL(run.output, "6\n5.0\n200\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A `return` above a function's call to itself settles its type, a written number as an i64, so recursion needs no
// types written, through another function too (docs/design/functions.md).
TEST(aReturnAboveTheSelfCallSettlesItsType) {
    const ProgramRun run = buildAndRun("returnAbove", R"(fib(n) :=
    if n < 2 then
        return n
    return fib(n - 1) + fib(n - 2)
fact(n) :=
    if n < 2 then
        return 1
    return n * fact(n - 1)
isEven(n) :=
    if n == 0 then
        return 1
    return isOdd(n - 1)
isOdd(n) :=
    if n == 0 then
        return 0
    return isEven(n - 1)
print(fib(20))
print(fib(10.0))
print(fact(20))
print(isEven(10))
print(isOdd(7))
)");
    CHECK_EQUAL(run.output, "6765\n55.0\n2432902008176640000\n1\n1\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// The right side of `and` and `or` runs only when the left doesn't decide: here it would divide by zero.
TEST(andAndOrSkipTheirRightSide) {
    const ProgramRun run = buildAndRun("shortCircuit", R"(n := 0
if n != 0 and 10 // n > 1 then
    print(1)
else
    print(2)
if n == 0 or 10 // n > 1 then
    print(3)
if n == 0 and n < 1 then
    print(4)
if n != 0 or n > 1 then
    print(5)
if not (n > 0) then
    print(6)
if -1 < n <= 0 then
    print(7)
)");
    CHECK_EQUAL(run.output, "2\n3\n4\n6\n7\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// Decimals compute and compare; `nan` equals nothing, itself included (docs/research/LOWERING.md).
TEST(decimalsComputeAndCompare) {
    const ProgramRun run = buildAndRun("decimals", R"(x := 0.1 + 0.2
if x > 0.3 then
    print(1)
if x != 0.3 then
    print(2)
whole := 7
half := whole / 2
if half == 3.5 then
    print(3)
zero := 0.0
infinite := 1.0 / zero
if infinite > 1e308 then
    print(4)
notANumber := zero / zero
if notANumber != notANumber then
    print(5)
if notANumber == notANumber then
    print(6)
if notANumber < 1.0 or notANumber >= 1.0 then
    print(7)
scaled(v: f64) -> f64 := -v * 2.0
if scaled(1.5) == -3.0 then
    print(8)
)");
    CHECK_EQUAL(run.output, "1\n2\n3\n4\n5\n8\n");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(anOverflowStopsTheProgram) {
    const ProgramRun run = buildAndRun("addOverflow", R"(print(1)
x := 9223372036854775807
y := x + 1
print(y)
)");
    CHECK_EQUAL(run.output, "1\n");
    CHECK_EQUAL(run.errors, runtimeError("9223372036854775807 + 1 doesn't fit in i64", 3, 8));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(aSubtractionOverflowNamesItsNumbers) {
    const ProgramRun run = buildAndRun("subtractOverflow", R"(x := -9223372036854775807
x -= 2
)");
    CHECK_EQUAL(run.errors, runtimeError("-9223372036854775807 - 2 doesn't fit in i64", 2, 3));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(aMultiplicationOverflowInAFunction) {
    const ProgramRun run = buildAndRun("multiplyOverflow", R"(grow(n: i64) -> i64 :=
    return n * 3
print(grow(3074457345618258602))
print(grow(3074457345618258603))
)");
    CHECK_EQUAL(run.output, "9223372036854775806\n");
    CHECK_EQUAL(run.errors, textLines({"error at run time: 3074457345618258603 * 3 doesn't fit in i64",
                                       " --> program.car:2:14 in grow", "called from program.car:4:7"}));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// The call stack, one line a call, innermost first (docs/design/errors.md); at -O2 grow and update are inlined into
// the script's lines, and buildAndRun checks the stack reads the same as at -O0.
TEST(aRunTimeErrorShowsItsCallStack) {
    const ProgramRun run = buildAndRun("callStack", R"(grow(x: i64) -> i64 := x * 1000000000000
update(x: i64) -> i64 := grow(x) + 1
print(update(10000000))
)");
    CHECK_EQUAL(run.errors, textLines({"error at run time: 10000000 * 1000000000000 doesn't fit in i64",
                                       " --> program.car:1:26 in grow", "called from program.car:2:26 in update",
                                       "called from program.car:3:7"}));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// Two inlined calls that can fail alike, and one call in each branch: LLVM would merge each pair into one call, with
// no line of its own (lowering's nomerge). buildAndRun checks the stack reads the same as at -O0.
TEST(callsThatCouldMergeKeepTheirLines) {
    const ProgramRun inlined = buildAndRun("mergedInlined", R"(fib(n: i64) :=
    a := 0
    b := 1
    for i in 1 .. n do
        next := a + b
        a = b
        b = next
    return a
print(fib(91))
print(fib(92))
)");
    CHECK_EQUAL(inlined.errors,
                textLines({"error at run time: 4660046610375530309 + 7540113804746346429 doesn't fit in i64",
                           " --> program.car:5:19 in fib", "called from program.car:10:7"}));
    const ProgramRun branches = buildAndRun("mergedBranches", R"(down(n: i64) -> i64 :=
    if n == 0 then return 1 // n
    below := 0
    if n % 2 == 0 then below = down(n - 2)
    else below = down(n - 1)
    return below + 1
print(down(5))
)");
    CHECK_EQUAL(branches.errors, textLines({"error at run time: division by zero", " --> program.car:2:29 in down",
                                            "called from program.car:4:32 in down, 2 times",
                                            "called from program.car:5:18 in down", "called from program.car:7:7"}));
}

// Too small for its type, a written decimal is the nearest there is, 0.0; only too large is an error.
TEST(aWrittenDecimalTooSmallIsZero) {
    const ProgramRun run =
        buildAndRun("tooSmallDecimal", "x: f32 = 1e-60\nprint(1e-400, -1e-400, x, 1.7976931348623157e308)\n");
    CHECK_EQUAL(run.output, std::string("0.0 -0.0 0.0 1.7976931348623157e308\n"));
}

// Past every f32 (or f64) but an infinity: compared by true value, never refused (docs/design/comparisons.md).
TEST(aComparisonWithANumberTooLargeForItsTypeIsExact) {
    const ProgramRun run = buildAndRun("tooLargeCompared", R"(compare(x) :=
    print(x < 1e39, x <= 1e39, x > 1e39, x >= 1e39)
    print(x < -1e39, x <= -1e39, x > -1e39, x >= -1e39)
    print(x < 10^39, x > 10^400, 0 < x < 1e39, x < 1e39 / 1e10)
half: f32 = 0.5
most: f32 = inf
least: f32 = -inf
compare(half)
compare(most)
compare(least)
)");
    CHECK_EQUAL(run.output, textLines({"true true false false", "false false true true", "true false true true",
                                       "false false true true", "false false true true", "false true false false",
                                       "true true false false", "true true false false", "true false false true"}));
}

// A copy is named by its parameters as a definition writes them, so two copies of one function are told apart
// (docs/design/errors.md); written types are named too, and a function with every type written keeps its name.
TEST(theCallStackNamesTheCopy) {
    const ProgramRun run = buildAndRun("copyNames", R"(grow(x, n: i64) -> i64 :=
    if x > 0 then
        return n * 1000000000000
    return 0
print(grow(2.5, 1))
print(grow(1, 10000000))
)");
    CHECK_EQUAL(run.output, std::string("1000000000000") + "\n");
    CHECK_EQUAL(run.errors,
                textLines({"error at run time: 10000000 * 1000000000000 doesn't fit in i64",
                           " --> program.car:3:18 in grow(x: i64, n: i64)", "called from program.car:6:7"}));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// Deep recursion folds into one line; at -O2 the calls stay calls, as the checked + keeps the recursion from
// becoming a loop.
TEST(deepRecursionFoldsIntoOneLine) {
    const ProgramRun run = buildAndRun("deepRecursion", R"(down(n: i64) -> i64 :=
    if n == 0 then return 1 // n
    return down(n - 1) + 1
print(down(1000))
)");
    CHECK_EQUAL(run.errors,
                textLines({"error at run time: division by zero", " --> program.car:2:29 in down",
                           "called from program.car:3:12 in down, 1,000 times", "called from program.car:4:7"}));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(negatingTheSmallestWholeNumberOverflows) {
    const ProgramRun run = buildAndRun("negateOverflow", R"(smallest := -9223372036854775807 - 1
print(-smallest)
)");
    CHECK_EQUAL(run.errors, runtimeError("-(-9223372036854775808) doesn't fit in i64", 2, 7));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(theSmallestWholeNumberFloorDividedByMinusOneOverflows) {
    const ProgramRun run = buildAndRun("floorDivideOverflow", R"(smallest := -9223372036854775807 - 1
minusOne := -1
print(smallest // minusOne)
)");
    CHECK_EQUAL(run.errors, runtimeError("-9223372036854775808 // -1 doesn't fit in i64", 3, 16));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// Dividing by a whole zero stops the program, whichever division (docs/design/numbers.md).
TEST(floorDividingByAWholeZeroStops) {
    const ProgramRun run = buildAndRun("floorDivideByZero", R"(n := 0
print(5 // n)
)");
    CHECK_EQUAL(run.errors, runtimeError("division by zero", 2, 9));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(theRemainderByAWholeZeroStops) {
    const ProgramRun run = buildAndRun("remainderByZero", R"(n := 0
print(5 % n)
)");
    CHECK_EQUAL(run.errors, runtimeError("division by zero", 2, 9));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

TEST(dividingByAWholeZeroStopsEvenZeroByZero) {
    const ProgramRun run = buildAndRun("divideByZero", R"(n := 0
half := 0 / n
)");
    CHECK_EQUAL(run.errors, runtimeError("division by zero", 2, 11));
    CHECK_EQUAL(run.exitCode, runtimeErrorExitCode);
}

// A short body on its header's line runs as a block of that one line (docs/design/syntax.md).
TEST(oneLineBodiesRun) {
    const ProgramRun run = buildAndRun("oneLineBodies", R"(fib(n: i64) -> i64 :=
    if n < 2 then return n
    return fib(n - 1) + fib(n - 2)
total := 0
add(amount: i64) := print(amount)
for i in 0 ..< 5 do total += fib(i)
while total > 4 do total -= 3
if total == 1 then print(10)
elif total == 4 then print(40)
else print(0)
add(total)
)");
    CHECK_EQUAL(run.output, "40\n4\n");
    CHECK_EQUAL(run.exitCode, 0);
}

// `true` and `false`, of type `bool`, printed as written (docs/design/names.md): in variables, consts, defaults,
// tuples, returns, `not`, `==`, and `while true:`.
TEST(trueAndFalseRunAndPrintAsWritten) {
    const ProgramRun run = buildAndRun("trueAndFalse", R"(const debug := false
const shown: bool = true
isSmall(n: i64) -> bool := n < 10
greet(loud: bool = false) :=
    if loud then print(1)
    else print(0)
found: bool = false
print(found)
print(true)
print(not debug)
print(isSmall(3) == true)
print((found, 2.5, shown))
print((ok := true, n := 3))
greet()
greet(loud = true)
count := 0
while true do
    count += 1
    if count == 3 then break
print(count)
print((true and false) or true)
)");
    CHECK_EQUAL(run.output, "false\ntrue\ntrue\ntrue\n(false, 2.5, true)\n(ok := true, n := 3)\n0\n1\n3\ntrue\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}
