#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "program_text.h"

#include <sstream>
#include <string>
#include <vector>

// `const`: a number, a tuple or a struct with a name, worked out while compiling; it acts exactly as if written in its
// place (docs/design/consts.md).

namespace {

// Each message's stable name, in the order of the source.
std::vector<std::string> messages(const std::string& text) {
    auto front = runFrontEnd(text, Through::check);
    std::vector<std::string> names;
    for (const diagnostics::Diagnostic& message : front->collector.sorted()) {
        names.emplace_back(diagnostics::stableName(message.kind));
    }
    return names;
}

// The checked program of one function, or "messages" when the text gave any.
Lines checkedProgram(const std::string& text, std::string_view function = "script") {
    auto front = runFrontEnd(text, Through::check);
    if (!front->collector.empty()) {
        return {"messages"};
    }
    return programText(front->program, front->names, function);
}

// How many instructions the program's functions hold, and how many written numbers and tuple parts.
std::string programSize(const std::string& text) {
    const program::Program& program = runFrontEnd(text, Through::check)->program;
    std::size_t instructions = 0;
    for (const program::Function& function : program.functions) {
        instructions += function.instructions.size();
    }
    return std::to_string(instructions) + " instructions, " + std::to_string(program.integers.size()) +
           " whole numbers, " + std::to_string(program.decimals.size()) + " decimals, " +
           std::to_string(program.arguments.size()) + " arguments and parts";
}

using Messages = std::vector<std::string>;

} // namespace

// The broken line names `g`, not the word `const`, so its uses stay silent.
TEST(aBrokenConstsUsesStaySilent) {
    CHECK_EQUAL(messages("const g := 1 +\nprint(g)\n"), (Messages{"expected-expression"}));
}

TEST(aConstMeetsATypeAsItsNumberWould) {
    CHECK_EQUAL(checkedProgram("const g := 9.81\nt: f32 = 2.0\ny := g * t\n"),
                checkedProgram("t: f32 = 2.0\ny := 9.81 * t\n"));
    CHECK_EQUAL(checkedProgram("const g := 9.81\ny := g\n"), checkedProgram("y := 9.81\n"));
    CHECK_EQUAL(checkedProgram("const n := 4\nslots: u8 = n\n"), checkedProgram("slots: u8 = 4\n"));
}

// Worked out step by step in the type met, as the formula written in place (docs/design/numbers.md).
TEST(aConstsFormulaIsWorkedOutInTheTypeItMeets) {
    CHECK_EQUAL(checkedProgram("const c := 0.1 * 0.1\nx: f32 = c\n"), checkedProgram("x: f32 = 0.1 * 0.1\n"));
    CHECK_EQUAL(checkedProgram("const big := 2^100\nn: i64 = big // 2^90\n"), checkedProgram("n: i64 = 1024\n"));
}

TEST(theScriptsConstsAreReadyBeforeAnythingRuns) {
    const std::string text = "print(fall(2.0))\nfall(t: f64) := 0.5 * g * t^2\nconst g := 9.81\n";
    CHECK_EQUAL(checkedProgram(text, "fall"), checkedProgram("fall(t: f64) := 0.5 * 9.81 * t^2\n", "fall"));
    CHECK_EQUAL(checkedProgram("const b := a * 2\nconst a := 3\nprint(b)\n"), checkedProgram("print(3 * 2)\n"));
}

// A const leaves nothing in the program; each use is its number.
TEST(aConstLeavesNoInstructions) {
    CHECK_EQUAL(checkedProgram("const h := 9.81 -> f32\nprint(1)\n"), checkedProgram("print(1)\n"));
    CHECK_EQUAL(checkedProgram("const g := 9.81\n"), (Lines{}));
    CHECK_EQUAL(programSize("const h := 9.81 -> f32\nconst n: u8 = 4\nprint(1)\n"), programSize("print(1)\n"));
}

TEST(aTypedConstKeepsItsType) {
    CHECK_EQUAL(checkedProgram("const h: f32 = 9.81\nprint(h)\n"), checkedProgram("print(9.81 -> f32)\n"));
    CHECK_EQUAL(checkedProgram("const h := 9.81 -> f32\nx := h\n"), checkedProgram("x := 9.81 -> f32\n"));
    CHECK_EQUAL(checkedProgram("const n: u64 = 18446744073709551615\nx := n\n"),
                checkedProgram("x := 18446744073709551615 -> u64\n"));
    CHECK_EQUAL(messages("const h: f32 = 9.81\nx: f64 = h\n"), (Messages{"mismatched-types"}));
    CHECK_EQUAL(messages("const n: u8 = 300\n"), (Messages{"number-doesnt-fit"}));
}

TEST(aConstTooLargeForWhereItIsUsedDoesntFit) {
    CHECK_EQUAL(messages("const big := 2^100\nprint(big)\n"), (Messages{"number-doesnt-fit"}));
}

// Only a zero typed in place warns (docs/design/numbers.md); a whole zero stops, as written in place.
TEST(aConstZeroDoesntWarn) {
    CHECK_EQUAL(messages("const zero := 0.0\nx := 1.0 / zero\n"), (Messages{}));
    CHECK_EQUAL(messages("x := 1.0 / 0.0\n"), (Messages{"decimal-division-by-zero"}));
    CHECK_EQUAL(messages("const n := 0\nprint(7 // n)\n"), (Messages{"division-by-zero"}));
}

TEST(twoConstsWorkedOutFromEachOtherAreALoop) {
    CHECK_EQUAL(messages("const a := b\nconst b := a\nprint(a)\n"), (Messages{"const-loop"}));
    CHECK_EQUAL(messages("const a := a + 1\n"), (Messages{"const-loop"}));
    CHECK_EQUAL(messages("const a := (1, b)\nconst b := (2, a)\nprint(a)\n"), (Messages{"const-loop"}));
    CHECK_EQUAL(messages("const a := (1, a[0])\nprint(a)\n"), (Messages{"const-loop"}));
}

TEST(aConstsNameIsTakenOnce) {
    CHECK_EQUAL(messages("const g := 1\ng := 2\n"), (Messages{"already-defined"}));
    CHECK_EQUAL(messages("const g := 1\nconst g := 2\n"), (Messages{"already-defined"}));
    CHECK_EQUAL(messages("g(x: f64) := x\nconst g := 1\n"), (Messages{"already-defined"}));
    CHECK_EQUAL(messages("const inf := 1\n"), (Messages{"already-defined"}));
    CHECK_EQUAL(messages("const g := 1\nf() :=\n    const g := 2\n"), (Messages{"already-defined"}));
    CHECK_EQUAL(messages("f(n: i64) :=\n    const n := 2\n"), (Messages{"already-defined"}));
}

// A function's own const (the user's choice, docs/design/consts.md).
TEST(aFunctionsConstIsItsNumber) {
    CHECK_EQUAL(checkedProgram("fall(t: f32) -> f32 :=\n    const g := 9.81\n    return 0.5 * g * t^2\n", "fall"),
                checkedProgram("fall(t: f32) -> f32 :=\n    return 0.5 * 9.81 * t^2\n", "fall"));
    CHECK_EQUAL(checkedProgram("f() :=\n    const h: f32 = 9.81\n    print(h)\n", "f"),
                checkedProgram("f() :=\n    print(9.81 -> f32)\n", "f"));
    CHECK_EQUAL(checkedProgram("const g := 9.81\nf() :=\n    const half := g / 2\n    print(half)\n", "f"),
                checkedProgram("f() :=\n    print(9.81 / 2)\n", "f"));
    CHECK_EQUAL(programSize("f() :=\n    const h: f32 = 9.81\n    print(1)\n"), programSize("f() :=\n    print(1)\n"));
}

// Seen from its line on, to its block's end, as a variable is; in a branch it ends with the branch, as each branch
// could give it another value.
TEST(aFunctionsConstIsSeenFromItsLineToItsBlocksEnd) {
    CHECK_EQUAL(messages("f() :=\n    print(g)\n    const g := 1\n"), (Messages{"unknown-name"}));
    CHECK_EQUAL(messages("x := 1\nif x < 2 then\n    const k := 3\n    print(k)\nprint(k)\n"),
                (Messages{"unknown-name"}));
    CHECK_EQUAL(messages("x := 1\nif x < 2 then\n    const k := 3\nelse\n    const k := 4\nprint(k)\n"),
                (Messages{"unknown-name"}));
}

TEST(aFunctionsConstIsntWorkedOutFromItsParameters) {
    CHECK_EQUAL(messages("f(n: i64) :=\n    const twice := n * 2\n"), (Messages{"not-constant"}));
}

namespace {

// The one message a text gives, its wording.
std::string onlyMessage(const std::string& text) {
    auto front = runFrontEnd(text, Through::check);
    const std::vector<diagnostics::Diagnostic> sorted = front->collector.sorted();
    if (sorted.size() != 1) {
        return std::to_string(sorted.size()) + " messages";
    }
    return std::string(diagnostics::stableName(sorted[0].kind)) + ": " + sorted[0].message;
}

} // namespace

// A const's formula is worked out while compiling: the message names what is only known as the program runs.
TEST(aConstsFormulaNamesWhatNeedsTheProgramRunning) {
    const std::string compiling = "not-constant: a const is worked out while compiling, but ";
    const std::string running = ", known only as the program runs";
    CHECK_EQUAL(onlyMessage("x := 2\nconst c := x * 2\n"), compiling + "`x` is the script's variable" + running);
    CHECK_EQUAL(onlyMessage("f(n: i64) :=\n    const twice := n * 2\n"), compiling + "`n` is a parameter" + running);
    CHECK_EQUAL(onlyMessage("f() :=\n    x := 2\n    const c := x\n"), compiling + "`x` is a variable" + running);
    CHECK_EQUAL(onlyMessage("half(x: f64) -> f64 := x / 2\nconst h := half(2.0)\n"),
                "not-constant: a const is worked out from numbers and other consts, but this calls `half`");
}

TEST(aConstCantChange) {
    CHECK_EQUAL(onlyMessage("const g := 9.81\ng = 9.8\n"), "const-cant-change: `g` is a const, which can't change");
    CHECK_EQUAL(onlyMessage("const h: f32 = 9.81\nh += 1.0\n"),
                "const-cant-change: `h` is a const, which can't change");
    CHECK_EQUAL(onlyMessage("f() :=\n    const g := 9.81\n    g = 1.0\n"),
                "const-cant-change: `g` is a const, which can't change");
}

// A tuple of numbers, `true`, `false` and other consts acts as it would written in its place (docs/design/consts.md).
TEST(aConstTupleActsAsWrittenInItsPlace) {
    const std::string soft = "soft(color: (f32, f32)) := print(color)\n";
    CHECK_EQUAL(checkedProgram("const c := (40, 200)\n" + soft + "soft(c)\n"),
                checkedProgram(soft + "soft((40, 200))\n"));
    CHECK_EQUAL(checkedProgram("const c := (40, 200)\nx := c\n"), checkedProgram("x := (40, 200)\n"));
    CHECK_EQUAL(checkedProgram("const c := (red := 40, on := true)\nx := c.red\n"),
                checkedProgram("x := (red := 40, on := true).red\n"));
    CHECK_EQUAL(checkedProgram("const c := (1, (2.5, false))\nx: (u8, (f32, bool)) = c\n"),
                checkedProgram("x: (u8, (f32, bool)) = (1, (2.5, false))\n"));
    CHECK_EQUAL(checkedProgram("const c := (true, false)\nx := c\n"), checkedProgram("x := (true, false)\n"));
}

// Its parts may be other consts, whole or a part of one, in any order, and it may be a function's own.
TEST(aConstTupleIsMadeOfOtherConsts) {
    CHECK_EQUAL(checkedProgram("const both := (one, size * 2)\nconst one := (1, 2)\nconst size := 8\nx := both\n"),
                checkedProgram("x := ((1, 2), 16)\n"));
    CHECK_EQUAL(checkedProgram("const one := (1, 2.5)\nconst part := one[1]\nx := part\n"),
                checkedProgram("x := 2.5\n"));
    CHECK_EQUAL(checkedProgram("const deep := (1, (true, 7))\nconst part := deep[1][1]\nx := part\n"),
                checkedProgram("x := 7\n"));
    CHECK_EQUAL(checkedProgram("f() :=\n    const c := (1, 2)\n    x := c\n", "f"),
                checkedProgram("f() :=\n    x := (1, 2)\n", "f"));
}

// A number read out of a written tuple stays a written number (the user's go, docs/design/consts.md).
TEST(aConstTuplesPartStaysAWrittenNumber) {
    const std::string pair = "const pair := (0.1, (300, 2^100))\n";
    CHECK_EQUAL(checkedProgram(pair + "x: f32 = 0.5\ny := x == pair[0]\n"),
                checkedProgram("x: f32 = 0.5\ny := x == 0.1\n"));
    CHECK_EQUAL(checkedProgram(pair + "x: u16 = pair[1][0]\n"), checkedProgram("x: u16 = 300\n"));
    CHECK_EQUAL(checkedProgram(pair + "n := pair[1][1] // 2^90\n"), checkedProgram("n := 1024\n"));
    CHECK_EQUAL(checkedProgram(pair + "z := pair[0]\n"), checkedProgram("z := 0.1\n"));
    CHECK_EQUAL(checkedProgram("const size := (wide := 480, tall := 320)\nconst half := size.wide / 2\nx := half\n"),
                checkedProgram("x := 240.0\n"));
    CHECK_EQUAL(checkedProgram("x: u8 = (40, 200)[0]\n"), checkedProgram("x: u8 = 40\n"));
    CHECK_EQUAL(checkedProgram("const inner := (1, (2, 0.5))\nx: (u8, f32) = inner[1]\n"),
                checkedProgram("x: (u8, f32) = (2, 0.5)\n"));
    // One with a type has it still.
    CHECK_EQUAL(messages("const c: (f32, u8) = (0.5, 3)\nx: f64 = c[0]\n"), (Messages{"mismatched-types"}));
    CHECK_EQUAL(messages("p := (0.1, 0.2)\nx: f32 = p[0]\n"), (Messages{"mismatched-types"}));
}

// What a written tuple holds beside the part read is still worked out: a call made, a list moved in and freed.
TEST(aWrittenTuplesOtherPartsAreWorkedOut) {
    const ProgramRun run = buildAndRun("otherParts", R"(shout(n: i64) :=
    print(n)
    return n
big := true
xs := [1, 2]
half: f32 = (shout(7), 0.5)[1]
print(half, ([3, 4], 5)[1], (xs, 6)[1], (if big then 1 else 2, 8)[1], (8, if big then 1 else 2)[1])
)");
    CHECK_EQUAL(run.output, "7\n0.5 5 6 8 1\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(aTypedConstTupleKeepsItsType) {
    CHECK_EQUAL(checkedProgram("const c: (f32, u8) = (0.1, 200)\nx := c\n"),
                checkedProgram("x := (0.1 -> f32, 200 -> u8)\n"));
    CHECK_EQUAL(checkedProgram("const c := (0.1 -> f32, 2)\nx := c\n"), checkedProgram("x := (0.1 -> f32, 2)\n"));
    CHECK_EQUAL(messages("const c: (f32, u8) = (0.1, 300)\n"), (Messages{"number-doesnt-fit"}));
    CHECK_EQUAL(messages("const c: (f32, u8) = (0.1, 2, 3)\n"), (Messages{"mismatched-types"}));
    CHECK_EQUAL(messages("const c: (x: i64, y: i64) = (y := 1, x := 2)\n"), (Messages{"part-names-differ"}));
    CHECK_EQUAL(messages("const c: (f32, f32) = (0.1, 0.2)\nx: (f64, f64) = c\n"), (Messages{"mismatched-types"}));
}

TEST(aConstTupleLeavesNoInstructions) {
    const std::string consts = "const c := (1, (2.5, true))\nconst d: (f32, u8) = (0.5, 3)\nconst e := c[1][0]\n";
    CHECK_EQUAL(programSize(consts + "print(1)\n"), programSize("print(1)\n"));
}

TEST(aConstTupleHoldsOnlyWhatIsKnownWhileCompiling) {
    CHECK_EQUAL(messages("x := 2\nconst c := (1, x)\n"), (Messages{"not-constant"}));
    CHECK_EQUAL(messages("half(x: f64) -> f64 := x / 2\nconst c := (1, half(2.0))\n"), (Messages{"not-constant"}));
    CHECK_EQUAL(messages("const c := (1, [2])\n"), (Messages{"not-constant"}));
    CHECK_EQUAL(messages("f(n: i64) :=\n    const c := (1, n)\n"), (Messages{"not-constant"}));
    CHECK_EQUAL(messages("f(n: i64) :=\n    const one := (n, 1)[1]\n"), (Messages{"not-constant"}));
}

// Every way to change a variable's part, on a const's.
TEST(aConstTupleCantChange) {
    const std::string cant = "const-cant-change: `c` is a const, which can't change";
    CHECK_EQUAL(onlyMessage("const c := (1, 2)\nc = (3, 4)\n"), cant);
    CHECK_EQUAL(onlyMessage("const c := (1, 2)\nc[0] = 5\n"), cant);
    CHECK_EQUAL(onlyMessage("const c := (red := 1, blue := 2)\nc.red += 5\n"), cant);
    CHECK_EQUAL(onlyMessage("const c := (1, (2, true))\nc[1][0] = 5\n"), cant);
    CHECK_EQUAL(onlyMessage("const c := (1, 2)\nx := 0\nx, c[0] = 1, 5\n"), cant);
    const std::string more = "more(mut t: (i64, i64)) := t[0] += 1\nadd(mut n: i64) := n += 1\n";
    CHECK_EQUAL(onlyMessage("const c := (1, 2)\n" + more + "more(c)\n"),
                "const-cant-change: `more` changes `c`, a const, which can't change");
    CHECK_EQUAL(onlyMessage("const c := ((1, 2), 3)\n" + more + "more(c[0])\n"),
                "const-cant-change: `more` changes `c`, a const, which can't change");
    CHECK_EQUAL(onlyMessage("const c := (1, 2)\n" + more + "add(c[0])\n"),
                "const-cant-change: `add` changes `c`, a const, which can't change");
}

// Tried beside what a tuple already does: an `if`'s pick, a comparison, a default, unpacking, an unnamed function.
TEST(aConstTupleRunsAsWritten) {
    const ProgramRun run = buildAndRun("constantTuples", R"(Divides := interface
    writtenWhole -> ThisType
    (a: ThisType) / (b: ThisType) -> ThisType
draw(green)
const green := (red := 40, green := 200, blue := 80)
const grey := (120, 120, 120)
const edges := (0.1, true)
draw(color: (i64, i64, i64) = grey) := print(color, color == grey)
soft(color: (f32, f32, f32)) := print(color)
apply(f, x) := f(x)
third[T: Divides](x: T) -> T :=
    const parts := (1, 3 -> T)
    return apply(y => y / parts[1], x)
draw()
soft(grey)
for i in 0 .. 1 do draw(if i == 0 then green else grey)
print(green, green.blue, edges)
r, g, b := grey
copy := green
copy.red = 1
print(r + g + b, copy, green)
twice := x => x * green.red
print(twice(2))
colors := [green, green]
colors[0][1] = 7
print(colors)
print(third(1.5), third(0.75 -> f32))
)");
    CHECK_EQUAL(run.output, R"((40, 200, 80) false
(120, 120, 120) true
(120.0, 120.0, 120.0)
(40, 200, 80) false
(120, 120, 120) true
(red := 40, green := 200, blue := 80) 80 (0.1, true)
360 (red := 1, green := 200, blue := 80) (red := 40, green := 200, blue := 80)
80
[(red := 40, green := 7, blue := 80), (red := 40, green := 200, blue := 80)]
0.5 0.25
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// What a blind reader predicted from the rule alone, where no other test looks (docs/architecture/blind-reader.md).
TEST(aConstTupleMeetsEachPlaceAsWritten) {
    const ProgramRun run = buildAndRun("constantTuplePlaces", R"(const box := ((1, 2), (3, 4))
p := box
p[1][0] = 9
print(p, box)
const c := (0.1, 3)
x: f32 = 0.1
print((x, 3) == c)
xs: List[(f32, f32)] = [c]
xs.append(c)
for q in mut xs do q[1] += c[0]
print(xs, c)
Lamp := struct
    color: (f64, f64) = warm
const warm := (1, 0.5)
lamp := Lamp()
lamp.color[1] = 9
print(lamp, Lamp(), Lamp(c))
origin() := box[0]
o := origin()
o[0] = 50
print(o, origin())
const none := (0, 0)
bounds(d: f64) :=
    if d < 0 then return none
    return (low := -d, high := d)
print(bounds(-1.0), bounds(2.0))
const flags := (true, (-1, 300))
n := 2
if flags[0] then print(n^flags[1][0], flags[1][0]^2)
small: u8 = 200
print(wrap(small + flags[1][1]))
const span := (first := 1, end := 3)
ys := [10, 20, 30, 40, 50]
for i in span.first .. span.end do ys[i] += i
print(ys[span.first .. span.end])
a: f32 = 0.5
b := 7.5
a, b = span
print(a, b)
const k := 1
print(span[k])
s: (u8, f32) = span.values()
print(s)
)");
    CHECK_EQUAL(run.output, R"(((1, 2), (9, 4)) ((1, 2), (3, 4))
true
[(0.1, 3.1), (0.1, 3.1)] (0.1, 3)
Lamp(color = (1.0, 9.0)) Lamp(color = (1.0, 0.5)) Lamp(color = (0.1, 3.0))
(50, 2) (1, 2)
(low := 0.0, high := 0.0) (low := -2.0, high := 2.0)
0.5 1
244
[21, 32, 43]
1.0 3.0
3
(1, 3.0)
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// A struct with every field given is a const too, as built in its place (docs/design/consts.md).
TEST(aConstStructActsAsBuiltInItsPlace) {
    const std::string ball = "Ball := struct\n    x: f64\n    radius: f32\n";
    const std::string both = ball + "Both := struct\n    one: Ball\n    two: (bool, i64)\n";
    CHECK_EQUAL(checkedProgram(ball + "const b := Ball(1, 2.5)\ny := b\n"),
                checkedProgram(ball + "y := Ball(1, 2.5)\n"));
    CHECK_EQUAL(checkedProgram(ball + "const b := Ball(radius = r, x = 2^3)\nconst r := 0.1\ny := b\n"),
                checkedProgram(ball + "y := Ball(8, 0.1)\n"));
    CHECK_EQUAL(checkedProgram(both + "const b := Ball(1, 2.5)\nconst p := Both(b, (true, 7))\ny := p\n"),
                checkedProgram(both + "y := Both(Ball(1, 2.5), (true, 7))\n"));
    CHECK_EQUAL(checkedProgram(ball + "f() :=\n    const b := Ball(1, 2.5)\n    y := b\n", "f"),
                checkedProgram(ball + "f() :=\n    y := Ball(1, 2.5)\n", "f"));
}

// One whose blank its numbers don't settle takes the kind it meets, as in place.
TEST(aConstStructWithABlankTakesTheKindItMeets) {
    const std::string pair = "Pair[T] := struct\n    a: T\n    b: T\n";
    CHECK_EQUAL(checkedProgram(pair + "const p := Pair(1, 2)\ny: Pair[f32] = p\nz := p\n"),
                checkedProgram(pair + "y: Pair[f32] = Pair(1, 2)\nz := Pair(1, 2)\n"));
    CHECK_EQUAL(checkedProgram(pair + "const p: Pair[u8] = Pair(1, 2)\ny := p\n"),
                checkedProgram(pair + "y: Pair[u8] = Pair(1, 2)\n"));
    CHECK_EQUAL(messages(pair + "const p: Pair[u8] = Pair(1, 300)\n"), (Messages{"number-doesnt-fit"}));
    CHECK_EQUAL(messages(pair + "const p: Pair[u8] = Pair(1, 2)\ny: Pair[f32] = p\n"), (Messages{"mismatched-types"}));
}

TEST(aConstStructLeavesNoInstructions) {
    const std::string ball = "Ball := struct\n    x: f64\n    y: f64\n    check x < y\n";
    const std::string structs = ball + "Pair[T] := struct\n    a: T\n    b: T\n";
    CHECK_EQUAL(programSize(structs + "const b := Ball(1, 2)\nconst p := (Pair(1, b.x * 2), b)\nprint(1)\n"),
                programSize(structs + "print(1)\n"));
}

// Its check is worked out while compiling, used or not (the user's choice, docs/design/consts.md).
TEST(aConstStructBreakingItsCheckIsTold) {
    const std::string bounds = "Bounds := struct\n    low: f64\n    high: f64\n    check low <= high\n";
    const std::string two = bounds + "Two := struct\n    a: Bounds\n    n: i64\n";
    const std::string broken = "check-fails: `Bounds`'s check fails here: `low <= high`";
    CHECK_EQUAL(onlyMessage(bounds + "const b := Bounds(2, 1)\n"), broken);
    CHECK_EQUAL(onlyMessage(bounds + "const b := Bounds(2, 1)\nprint(b)\nf() := b\nprint(f(), b)\n"), broken);
    CHECK_EQUAL(onlyMessage(bounds + "f() :=\n    const b := Bounds(2, 1)\n"), broken);
    CHECK_EQUAL(onlyMessage(bounds + "f(x) :=\n    const b := Bounds(2, 1)\n    return x\nprint(f(1), f(2.5))\n"),
                broken);
    CHECK_EQUAL(onlyMessage(bounds + "f(x) :=\n    const b := Bounds(2, 1)\n    return x\n"), broken);
    CHECK_EQUAL(onlyMessage(bounds + "const b := (1, Bounds(2, 1).low)\n"), broken);
    CHECK_EQUAL(onlyMessage(two + "const t := Two(Bounds(2, 1), 3)\n"), broken);
    CHECK_EQUAL(messages(bounds + "const b := Bounds(1, 1)\n"), (Messages{}));
    CHECK_EQUAL(messages(bounds + "const b := Bounds(1, nan)\n"), (Messages{"check-fails"}));
    CHECK_EQUAL(messages(bounds + "const b := if 1 < 2 then Bounds(1, 2) else Bounds(2, 1)\n"), (Messages{}));
}

// A kind it only meets later can break the check too: both numbers are one f32.
TEST(aConstStructsCheckIsTriedForEachKindItMeets) {
    const std::string pair = "Pair[T: Ordered] := struct\n    a: T\n    b: T\n    check a < b\n";
    CHECK_EQUAL(messages(pair + "const p := Pair(2, 1)\n"), (Messages{"check-fails"}));
    CHECK_EQUAL(messages(pair + "const p := Pair(2, 1)\ny := p\n"), (Messages{"check-fails"}));
    CHECK_EQUAL(messages(pair + "const p := (Pair(2, 1), 3)\n"), (Messages{"check-fails"}));
    CHECK_EQUAL(messages(pair + "const p := Pair(2, 1)\nconst q := p\n"), (Messages{"check-fails"}));
    CHECK_EQUAL(messages(pair + "const p := Pair(16777216, 16777217)\ny := p\n"), (Messages{}));
    CHECK_EQUAL(messages(pair + "const p := Pair(16777216, 16777217)\ny: Pair[f32] = p\n"), (Messages{"check-fails"}));
    CHECK_EQUAL(messages(pair + "const p: Pair[f32] = Pair(16777216, 16777217)\n"), (Messages{"check-fails"}));
}

TEST(aConstStructsCheckThatStopsOrNeedsTheProgramIsTold) {
    CHECK_EQUAL(onlyMessage("Half := struct\n    n: i64\n    check 10 // n > 1\nconst h := Half(0)\n"),
                "check-fails: `Half`'s check stops here: division by zero");
    CHECK_EQUAL(onlyMessage("Small := struct\n    n: u8\n    check n + n < 200\nconst s := Small(130)\n"),
                "check-fails: `Small`'s check stops here: 130 + 130 doesn't fit in u8");
    const std::string isFine = "isFine(n: i64) := n > 1\nOwn := struct\n    n: i64\n    check n > 5 or isFine(n)\n";
    CHECK_EQUAL(onlyMessage(isFine + "const o := Own(3)\n"),
                "not-built-yet: a const `Own` whose check calls `isFine` isn't built yet");
    // Never asked, as the left side decides.
    CHECK_EQUAL(messages(isFine + "const o := Own(6)\n"), (Messages{}));
    // A struct built in another's check.
    const std::string in = "In := struct\n    n: i64\n    check n > 0\n";
    const std::string out = in + "Out := struct\n    n: i64\n    check In(n - 1).n < 9\n";
    CHECK_EQUAL(messages(out + "const o := Out(2)\n"), (Messages{}));
    CHECK_EQUAL(onlyMessage(out + "const o := Out(1)\n"), "check-fails: `In`'s check fails here: `n > 0`");
    CHECK_EQUAL(onlyMessage(isFine + "Box := struct\n    own: Own\nconst b := Box(Own(3))\n"),
                "not-built-yet: a const `Own` whose check calls `isFine` isn't built yet");
    // The built-in maths functions are no functions of the program's own.
    const std::string leg = "Leg := struct\n    a: f64\n    b: f64\n    check sqrt(a^2 + b^2) <= 5\n";
    CHECK_EQUAL(messages(leg + "const l := Leg(3, 4)\n"), (Messages{}));
    CHECK_EQUAL(onlyMessage(leg + "const l := Leg(6, 8)\n"),
                "check-fails: `Leg`'s check fails here: `sqrt(a^2 + b^2) <= 5`");
}

// A default left out is worked out as if written there (docs/design/arguments.md): naming a const, a field above it, or
// building a struct leaving its own out.
TEST(aConstStructLeavesFieldsToTheirDefaults) {
    const std::string ball = "Ball := struct\n    x: f64\n    radius: f64 = normal\n    height: f64 = radius * 2\n";
    const std::string normal = "const normal := 2.0\n";
    const Lines written = checkedProgram(ball + normal + "y := Ball(1, 2, 4)\n");
    CHECK_EQUAL(checkedProgram(ball + "const b := Ball(1)\n" + normal + "y := b\n"), written);
    CHECK_EQUAL(checkedProgram(ball + normal + "const b := Ball(height = 4, x = 1)\ny := b\n"), written);
    CHECK_EQUAL(checkedProgram(ball + normal + "const b: Ball = Ball(1)\ny := b\n"), written);
    CHECK_EQUAL(checkedProgram(ball + normal + "f() :=\n    radius := 7\n    const b := Ball(1)\n    y := b\n", "f"),
                checkedProgram(ball + normal + "f() :=\n    radius := 7\n    y := Ball(1, 2, 4)\n", "f"));
    const std::string game = ball + "Game := struct\n    ball: Ball = Ball(3)\n    size: (i64, u8) = (1, 2)\n" + normal;
    CHECK_EQUAL(checkedProgram(game + "const g := (Game(), 1)\ny := g\n"),
                checkedProgram(game + "y := (Game(Ball(3, 2, 4), (1, 2)), 1)\n"));
    CHECK_EQUAL(checkedProgram(game + "const h := Game().ball.height + 1\ny := h\n"),
                checkedProgram(game + "y := 5.0\n"));
    const std::string steps = "Steps := struct\n    n: i64\n    sum: i64 = if n > 0 then Steps(n - 1).sum + n else 0\n";
    CHECK_EQUAL(checkedProgram(steps + "const s := Steps(4)\ny := s\n"), checkedProgram(steps + "y := Steps(4, 10)\n"));
}

TEST(aConstStructWithABlankLeavesFieldsToTheirDefaults) {
    const std::string lone = "Lone[T] := struct\n    x: T\n    again: T = x\n    radius: f64 = 1\n";
    CHECK_EQUAL(checkedProgram(lone + "const p: Lone[f32] = Lone(3)\ny := p\n"),
                checkedProgram(lone + "y: Lone[f32] = Lone(3, 3, 1)\n"));
    CHECK_EQUAL(checkedProgram(lone + "const p: (i64, Lone[f32]) = (1, Lone(3))\ny := p\n"),
                checkedProgram(lone + "y: (i64, Lone[f32]) = (1, Lone(3, 3, 1))\n"));
    CHECK_EQUAL(checkedProgram(lone + "const a := Lone(3).again\ny := a\n"), checkedProgram(lone + "y := 3\n"));
    CHECK_EQUAL(messages(lone + "const p: Lone[u8] = Lone(300)\n"), (Messages{"number-doesnt-fit"}));
    const ProgramRun run = buildAndRun("constStructDefaults", lone + R"(const p := Lone(3)
const q := (p, 2)
wide: Lone[f64] = p
print(p, wide, q[0].again)
print(q)
f() :=
    const inside := Lone(2.5)
    small: Lone[f32] = p
    print(inside, small)
f()
Whole := interface
    writtenWhole -> ThisType
One[T: Whole] := struct
    x: T = 1
const one := One()
two: One[f32] = one
print(one, two)
)");
    CHECK_EQUAL(run.output, R"(Lone(x = 3, again = 3, radius = 1.0) Lone(x = 3.0, again = 3.0, radius = 1.0) 3
(Lone(x = 3, again = 3, radius = 1.0), 2)
Lone(x = 2.5, again = 2.5, radius = 1.0) Lone(x = 3.0, again = 3.0, radius = 1.0)
One(x = 1) One(x = 1.0)
)");
    CHECK_EQUAL(run.errors, "");
}

// Its check meets the values worked out for it, for each kind too.
TEST(aConstStructsDefaultBreakingItsCheckIsTold) {
    const std::string ball = "Ball := struct\n    x: f64\n    radius: f64 = x - 2\n    check radius > 0\n";
    const std::string broken = "check-fails: `Ball`'s check fails here: `radius > 0`";
    CHECK_EQUAL(messages(ball + "const b := Ball(3)\n"), (Messages{}));
    CHECK_EQUAL(onlyMessage(ball + "const b := Ball(1)\n"), broken);
    CHECK_EQUAL(onlyMessage(ball + "f() :=\n    const b := Ball(1)\nf()\nprint(Ball(5))\n"), broken);
    CHECK_EQUAL(onlyMessage(ball + "f(x) :=\n    const b := Ball(1)\n    return x\n"), broken);
    CHECK_EQUAL(onlyMessage(ball + "Game := struct\n    ball: Ball = Ball(1)\nconst g := Game()\n"), broken);
    CHECK_EQUAL(messages(ball + "const a := Ball(1)\nconst b := Ball(2)\nconst c := Ball(3)\n"),
                (Messages{"check-fails", "check-fails"}));
    const std::string pair = "Pair[T: Ordered] := struct\n    a: T\n    b: T\n    n: i64 = 1\n    check a < b\n";
    CHECK_EQUAL(messages(pair + "const p := Pair(16777216, 16777217)\ny := p\n"), (Messages{}));
    CHECK_EQUAL(messages(pair + "const p := Pair(16777216, 16777217)\ny: Pair[f32] = p\n"), (Messages{"check-fails"}));
    CHECK_EQUAL(messages(pair + "const p := Pair(2, 1)\n"), (Messages{"check-fails"}));
    // A check building a struct that leaves a field out is worked out too.
    const std::string inside = "In := struct\n    n: i64\n    twice: i64 = n * 2\n";
    const std::string out = inside + "Out := struct\n    n: i64\n    check In(n).twice < 9\n";
    CHECK_EQUAL(messages(out + "const o := Out(4)\n"), (Messages{}));
    CHECK_EQUAL(onlyMessage(out + "const o := Out(5)\n"), "check-fails: `Out`'s check fails here: `In(n).twice < 9`");
}

// Only a default the const leaves out makes it wait for that default's consts.
TEST(aConstNeedsOnlyTheDefaultsItLeavesOut) {
    const std::string ball = "Ball := struct\n    x: f64\n    radius: f64 = size\n";
    CHECK_EQUAL(checkedProgram(ball + "const size := Ball(1, 3).radius\ny := size\n"),
                checkedProgram(ball + "const size := 3.0\ny := size\n"));
    CHECK_EQUAL(messages(ball + "const size := Ball(radius = 3, x = 1).radius\n"), (Messages{}));
    CHECK_EQUAL(onlyMessage(ball + "const size := Ball(1).radius\n"), "const-loop: `size` is worked out from itself");
    CHECK_EQUAL(onlyMessage(ball + "const size := half * 2\nconst half := Ball(1).radius\n"),
                "const-loop: `size` is worked out from itself, through `half`");
    const std::string outer = ball + "Outer := struct\n    ball: Ball = Ball(1)\n";
    CHECK_EQUAL(onlyMessage(outer + "const size := Outer().ball.x\n"), "const-loop: `size` is worked out from itself");
    CHECK_EQUAL(messages(outer + "const size := Outer(Ball(1, 2)).ball.x\n"), (Messages{}));
    // A lent field given builds the part, its other defaults left out.
    const std::string lent = ball + "Body := struct\n    use ball: Ball = Ball(1, 2)\n    n: i64 = 0\n";
    CHECK_EQUAL(onlyMessage(lent + "const size := Body(x = 1).n\n"), "const-loop: `size` is worked out from itself");
    CHECK_EQUAL(messages(lent + "const size := Body(x = 1, radius = 2).n\n"), (Messages{}));
    CHECK_EQUAL(messages(lent + "const size := Body(n = 1).n\n"), (Messages{}));
}

TEST(aConstsDefaultThatStopsOrNeedsTheProgramIsTold) {
    const std::string half = "half(x) := x / 2\nBall := struct\n    x: f64\n    radius: f64 = half(3)\n";
    const std::string calls =
        "not-constant: a const is worked out from numbers and other consts, but this calls `half`";
    CHECK_EQUAL(onlyMessage(half + "const b := Ball(1)\nprint(b, Ball(2))\n"), calls);
    CHECK_EQUAL(onlyMessage(half + "f() :=\n    const b := Ball(1)\n    print(b)\nf()\nprint(Ball(2))\n"), calls);
    CHECK_EQUAL(messages(half + "const b := Ball(1, 2)\nprint(b, Ball(2))\n"), (Messages{}));
    CHECK_EQUAL(onlyMessage("Part := struct\n    n: i64\n    share: i64 = 100 // n\nconst p := Part(0)\n"),
                "division-by-zero: `share`'s default stops here: division by zero");
    CHECK_EQUAL(onlyMessage("Bag := struct\n    n: i64\n    xs: List[f64] = [1]\nconst b := Bag(1)\n"),
                "not-constant: a const is worked out while compiling, but `xs`'s default needs the program running");
    CHECK_EQUAL(messages("Stack[T] := struct\n    xs: List[T] = []\nconst b := Stack()\n"), (Messages{"not-constant"}));
    CHECK_EQUAL(messages("Deep := struct\n    n: i64\n    m: i64 = Deep(n + 1).m\nconst d := Deep(0)\n"),
                (Messages{"not-built-yet"}));
    // A default wrong in itself is told once, where written.
    CHECK_EQUAL(messages("Wrong := struct\n    n: i64\n    m: i64 = 2.5\nconst w := Wrong(1)\nprint(w)\n"),
                (Messages{"mismatched-types"}));
    const std::string car = "speed := 2.0\nCar := struct\n    n: i64\n    m: f64 = speed\n";
    CHECK_EQUAL(messages(car + "const c := Car(1)\nprint(c)\n"), messages(car + "print(Car(1))\n"));
}

// What a default may be made of, each value as the program would have it; from the blind reader's cases.
TEST(aConstsDefaultsAreWorkedOutAsTheProgramWould) {
    const ProgramRun run = buildAndRun("constDefaultKinds", R"(const tenth := 0.1
const big := 2^100
const pair := (1, 2)
Mixed := struct
    a: f32 = tenth * tenth
    b: f64 = tenth + 0.2
    n: i64 = big // 2^90
    half: f64 = n / 2
    side: f64 = sqrt(half * 2)
    whole: i64 = floor(side + 0.5)
    isBig: bool = half > 10
const mixed := Mixed()
print(mixed)
print(mixed == Mixed())
Sheet := struct
    size: (f64, f64) = pair
    area: f64 = size[0] * size[1]
const sheet := Sheet()
print(sheet)
Vec := struct
    x: f64 = 4
    y: f64 = x / 2
const origin := Vec()
Ball := struct
    center: Vec = origin
    low: f64 = center.y - 1
const ball := Ball()
print(ball)
Twin[T] := struct
    one: T
    both: (T, T) = (one, one)
const twin := Twin(true)
print(twin)
Body := struct
    height: f64
    speed: f64 = height / 2
Thrown := struct
    use motion: Body
    radius: f64 = 0.5
const thrown := Thrown(height = 20)
print(thrown)
Draw := struct
    x: i64 = 7
    y: i64 = x
    size: i64 = 1
const draw := Draw(size = 5, 10)
print(draw)
Chain := struct
    x: f64
    r: f64 = first.r * 2
const second := Chain(1)
const first := Chain(1, 3)
print(first.r, second.r)
Limited := struct
    r: f64 = 2
    check r <= limit
const limit := Limited().r
print(limit)
)");
    CHECK_EQUAL(
        run.output,
        R"(Mixed(a = 0.010000001, b = 0.30000000000000004, n = 1024, half = 512.0, side = 32.0, whole = 32, isBig = true)
true
Sheet(size = (1.0, 2.0), area = 2.0)
Ball(center = Vec(x = 4.0, y = 2.0), low = 1.0)
Twin(one = true, both = (true, true))
Thrown(motion = Body(height = 20.0, speed = 10.0), radius = 0.5)
Draw(x = 7, y = 10, size = 5)
3.0 6.0
2.0
)");
    CHECK_EQUAL(run.errors, "");
}

TEST(aConstsDefaultRefusedIsToldByWhatItDoes) {
    const std::string calls = "not-constant: a const is worked out from numbers and other consts, but this calls ";
    const std::string vec =
        "Vec := struct\n    x: f64\n    twice(self) := self.x * 2\n(a: Vec) + (b: Vec) := Vec(a.x + b.x)\n";
    CHECK_EQUAL(onlyMessage(vec + "Ball := struct\n    at: Vec\n    r: f64 = at.twice()\nconst ball := Ball(Vec(1))\n"),
                calls + "`twice`");
    CHECK_EQUAL(onlyMessage(vec + "Ball := struct\n    at: Vec\n    r: Vec = at + at\nconst ball := Ball(Vec(1))\n"),
                calls + "`+`");
    CHECK_EQUAL(onlyMessage("half(x: f64) := x / 2\nIn := struct\n    r: f64 = half(4)\n" +
                            std::string("Out := struct\n    inner: In = In()\nconst o := Out()\n")),
                calls + "`half`");
    CHECK_EQUAL(onlyMessage("Byte := struct\n    a: u8\n    b: u8 = a + 1\nconst b := Byte(255)\n"),
                "number-doesnt-fit: `b`'s default stops here: 255 + 1 doesn't fit in u8");
    CHECK_EQUAL(onlyMessage("Box[T] := struct\n    value: T\n    count: i64 = 0\n    check count > 0\n" +
                            std::string("const b := Box(2.5)\n")),
                "check-fails: `Box`'s check fails here: `count > 0`");
    CHECK_EQUAL(messages("const size := 9.0\nBall := struct\n    size: f64\n    r: f64 = size\nconst b := Ball(1)\n"),
                (Messages{"ambiguous-name"}));
}

// A default may build a struct defined below it, its blank held by that struct's own default.
TEST(aDefaultBuildsAStructDefinedBelow) {
    const std::string first = "A := struct\n    a: f64 = Lone().x\n";
    const std::string lone =
        "Half := interface\n    writtenDecimal -> ThisType\nLone[T: Half] := struct\n    x: T = 1.5\n";
    CHECK_EQUAL(buildAndRun("defaultBuildsBelow", first + lone + "print(A())\n").output, "A(a = 1.5)\n");
    CHECK_EQUAL(buildAndRun("constBuildsBelow", first + lone + "const a := A()\nprint(a)\n").output, "A(a = 1.5)\n");
}

// What the program running is needed for is named, not the struct built around it.
TEST(aConstStructHoldsOnlyWhatIsKnownWhileCompiling) {
    const std::string ball = "Ball := struct\n    x: f64\n    radius: f64\n";
    const std::string compiling = "not-constant: a const is worked out while compiling, but ";
    const std::string running = ", known only as the program runs";
    CHECK_EQUAL(onlyMessage(ball + "speed := 2.0\nconst b := Ball(1, speed)\n"),
                compiling + "`speed` is the script's variable" + running);
    CHECK_EQUAL(onlyMessage(ball + "f(n: f64) :=\n    const b := Ball(1, n)\n"),
                compiling + "`n` is a parameter" + running);
    CHECK_EQUAL(onlyMessage(ball + "half(x: f64) -> f64 := x / 2\nf() :=\n    const b := Ball(1, half(2))\n"),
                "not-constant: a const is worked out from numbers and other consts, but this calls `half`");
    const std::string own = R"(Side := struct
    x: f64
    area(self) := self.x^2
(a: Side) + (b: Side) := Side(a.x + b.x)
const s := Side(3)
)";
    CHECK_EQUAL(messages(own + "const made := s.area()\n"), (Messages{"not-constant"}));
    CHECK_EQUAL(messages(own + "const made := s + Side(1)\n"), (Messages{"not-constant"}));
    CHECK_EQUAL(messages(ball + "const a := Ball(b.x, 1)\nconst b := Ball(a.x, 1)\n"), (Messages{"const-loop"}));
    CHECK_EQUAL(messages("Bag := struct\n    xs: List[f64]\nconst b := Bag([1, 2])\n"), (Messages{"not-constant"}));
}

TEST(aConstStructCantChange) {
    const std::string ball = "Ball := struct\n    x: f64\n    at: (f64, f64)\n    grow(mut self) := self.x += 1\n";
    const std::string made = ball + "const c := Ball(1, (2, 3))\n";
    const std::string cant = "const-cant-change: `c` is a const, which can't change";
    CHECK_EQUAL(onlyMessage(made + "c.x = 5\n"), cant);
    CHECK_EQUAL(onlyMessage(made + "c.at[0] += 5\n"), cant);
    CHECK_EQUAL(onlyMessage(made + "c = Ball(1, (2, 4))\n"), cant);
    CHECK_EQUAL(messages(made + "c.grow()\n"), (Messages{"const-cant-change"}));
    CHECK_EQUAL(messages(made + "more(mut b: Ball) := b.x += 1\nmore(c)\n"), (Messages{"const-cant-change"}));
    // Through a struct inside, a tuple's part, a `mut` name and a lent field.
    const std::string holder = ball + "Holder := struct\n    use ball: Ball\nconst c := Holder(Ball(1, (2, 3)))\n";
    CHECK_EQUAL(onlyMessage(holder + "c.ball.x = 5\n"), cant);
    CHECK_EQUAL(onlyMessage(holder + "c.x = 5\n"), cant);
    CHECK_EQUAL(onlyMessage(holder + "b := mut c.ball\nb.x = 5\n"), cant);
    CHECK_EQUAL(messages(holder + "c.ball.grow()\n"), (Messages{"const-cant-change"}));
    CHECK_EQUAL(onlyMessage(ball + "const c := (Ball(1, (2, 3)), 4)\nc[0].x = 5\n"), cant);
}

// A field has a type, where a plain tuple's part has none.
TEST(aConstStructsFieldKeepsItsType) {
    const std::string ball = "Ball := struct\n    x: f64\nconst b := Ball(0.1)\n";
    CHECK_EQUAL(messages(ball + "s: f32 = 2\nprint(s * b.x)\n"), (Messages{"mismatched-types"}));
    CHECK_EQUAL(messages(ball + "const half := b.x / 2\ny: f32 = half\n"), (Messages{"mismatched-types"}));
    CHECK_EQUAL(messages(ball + "const h: f32 = 0.5\nconst c := Ball(h)\n"), (Messages{"wrong-argument-type"}));
}

// A formula of numbers with a type, and of true and false, is worked out as one of plain numbers is.
TEST(aConstsFormulaMayHaveTypedNumbers) {
    CHECK_EQUAL(checkedProgram("const h: f32 = 9.81\nconst k := h * 2\ny := k\n"),
                checkedProgram("y := 19.62 -> f32\n"));
    CHECK_EQUAL(checkedProgram("const c := (true, 3)\nconst d := not c[0] or c[1] < 4\ny := d\n"),
                checkedProgram("y := true\n"));
    CHECK_EQUAL(checkedProgram("const n := if 1 < 2 then (3 -> u8) else (4 -> u8)\ny := n\n"),
                checkedProgram("y := 3 -> u8\n"));
    CHECK_EQUAL(onlyMessage("const n: u8 = 200\nconst m := n + n\n"), "number-doesnt-fit: 200 + 200 doesn't fit in u8");
    CHECK_EQUAL(onlyMessage("const n: u8 = 0\nconst m := 7 // n\n"), "division-by-zero: division by zero");
}

namespace {

// Formulas of two numbers `A` and `B`, each worked out as a const and from variables by the program, on one line.
class BothWays {
public:
    void add(const std::string& a, const std::string& b, const std::string& type,
             const std::vector<std::string>& formulas) {
        const std::string pair = std::to_string(pairs++);
        const std::string ends = pair + ": " + type + " = ";
        consts += "const a" + ends + a + "\nconst b" + ends + b + "\n";
        script += "x" + ends + a + "\ny" + ends + b + "\n";
        for (const std::string& formula : formulas) {
            const std::string name = "k" + std::to_string(count++);
            consts += "const " + name + " := " + with(formula, "a" + pair, "b" + pair) + "\n";
            script += "print(" + name + ", " + with(formula, "x" + pair, "y" + pair) + ")\n";
        }
    }

    std::string program() const {
        return consts + script;
    }

    std::size_t count = 0;

private:
    static std::string with(const std::string& formula, const std::string& a, const std::string& b) {
        std::string text;
        for (const char character : formula) {
            text += character == 'A' ? a : character == 'B' ? b : std::string(1, character);
        }
        return text;
    }

    std::size_t pairs = 0;
    std::string consts;
    std::string script;
};

} // namespace

// Every step a formula may take, worked out while compiling and by the program, to the bit.
TEST(aConstsFormulaIsWhatTheProgramWorksOut) {
    const std::vector<std::string> whole = {"A - B",
                                            "A * B",
                                            "A / B",
                                            "A // B",
                                            "A % B",
                                            "-A",
                                            "A^3",
                                            "A -> f32",
                                            "A -> i64",
                                            "wrap(A * A * A * A * A * A * A * A * A * A * A * A)",
                                            "wrap(A^40)",
                                            "wrap((A * 9) -> u8)",
                                            "A < B",
                                            "A == 7",
                                            "A >= 2.5",
                                            "A in 0 ..< 7",
                                            "A in 1 .. 90 by 3",
                                            "A in 1 <.. 90 by 6",
                                            "A in 90 .. 0 by -83",
                                            "clamp(A, 0 .. 5)",
                                            "clamp(A, 0 ..< 5)",
                                            "fastPower(A, 2)",
                                            "sqrt(A)",
                                            "not (A < B) or B < 0",
                                            "if A < B then A else B",
                                            "floor(A / 2)"};
    const std::vector<std::string> decimal = {"A + B",
                                              "A - B",
                                              "A * B",
                                              "A / B",
                                              "A // B",
                                              "A % B",
                                              "-A",
                                              "A^3",
                                              "A^B",
                                              "A^-2",
                                              "A^0.5",
                                              "fastPower(A, 7)",
                                              "fastPower(A, -3)",
                                              "sqrt(A)",
                                              "sin(A)",
                                              "cos(A)",
                                              "floor(A)",
                                              "round(A)",
                                              "trunc(-A)",
                                              "clamp(A, 0 ..< 1)",
                                              "clamp(A, 2 <.. 3)",
                                              "A < B",
                                              "A != B",
                                              "A in 0 <.. 2",
                                              "A in 1.5 <.. 2",
                                              "A in 1.5 .. 2",
                                              "A -> f32",
                                              "A * 3",
                                              "1 / A < B < 9"};
    BothWays formulas;
    formulas.add("7", "-2", "i32", whole);
    formulas.add("-13", "5", "i64", whole);
    formulas.add("-9007199254740993", "2", "i64",
                 {"A -> f64", "A < -9007199254740992.0", "A == (A -> f64)", "A // B", "A % B"});
    formulas.add("18446744073709551615", "3", "u64", {"A // B", "A % B", "A -> f32", "A > 1.5", "A in 0 .. A by 5"});
    formulas.add("0.1", "0.7", "f64", decimal);
    formulas.add("0.1", "0.7", "f32", decimal);
    formulas.add("1.5", "-0.3", "f64", decimal);
    formulas.add("2.5", "-0.3", "f32", decimal);
    const ProgramRun run = buildAndRun("constFormulas", formulas.program());
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
    std::istringstream lines(run.output);
    std::size_t printed = 0;
    for (std::string line; std::getline(lines, line); ++printed) {
        const std::size_t middle = line.find(' ');
        CHECK_EQUAL(std::to_string(printed) + ": " + line.substr(0, middle),
                    std::to_string(printed) + ": " + line.substr(middle + 1));
    }
    CHECK_EQUAL(printed, formulas.count);
}

// Tried beside what a struct already does: methods, lent fields, a default, operators, a list, an interface.
TEST(aConstStructRunsAsBuilt) {
    const ProgramRun run = buildAndRun("constantStructs", R"(Vec2 := struct
    x: f64
    y: f64
    length2(self) := self.x^2 + self.y^2
(a: Vec2) + (b: Vec2) := Vec2(a.x + b.x, a.y + b.y)
Ball := struct
    use position: Vec2
    radius: f64
    check radius > 0 and radius^2 < limit
const limit := 100
const start := Ball(position = Vec2(3, 4), radius = small.radius * 2)
const small := Ball(position = origin, radius = 0.5)
const origin := Vec2(0, 0)
Sized := interface
    length2(self) -> f64
Lamp := struct
    at: Vec2 = origin
    on: bool = true
measure(s: Sized) := s.length2()
moved(b: Ball = start) :=
    c := b
    c.x += 1
    return c
print(start, start.radius, start.x, start.position.length2(), start.length2())
print(moved(), moved(small), start)
print(origin + start.position, origin == Vec2(0, 0), small == start, measure(origin))
print(Lamp(), Lamp(at = start.position))
balls := [start, small]
balls[0].radius = 3
print(balls[0], balls[1], start.radius)
copied := start.copy()
copied.position = Vec2(9, 9)
print(copied.x, start.x)
for i in 0 .. 1 do print((if i == 0 then start else small).radius)
Pair[T: Ordered] := struct
    a: T
    b: T
    check a < b
const pair := Pair(1, 2)
halves: Pair[f64] = pair
print(pair, halves, pair.b)
later := () => start.y
print(later())
tenth: f32 = 0.1
const mixed := (Vec2(0.1, 0), 0.1)
print(tenth == mixed[1], tenth == mixed[0].x)
)");
    CHECK_EQUAL(run.output, R"(Ball(position = Vec2(x = 3.0, y = 4.0), radius = 1.0) 1.0 3.0 25.0 25.0
Ball(position = Vec2(x = 4.0, y = 4.0), radius = 1.0) Ball(position = Vec2(x = 1.0, y = 0.0), radius = 0.5) Ball(position = Vec2(x = 3.0, y = 4.0), radius = 1.0)
Vec2(x = 3.0, y = 4.0) true false 0.0
Lamp(at = Vec2(x = 0.0, y = 0.0), on = true) Lamp(at = Vec2(x = 3.0, y = 4.0), on = true)
Ball(position = Vec2(x = 3.0, y = 4.0), radius = 3.0) Ball(position = Vec2(x = 0.0, y = 0.0), radius = 0.5) 1.0
9.0 3.0
1.0
0.5
Pair(a = 1, b = 2) Pair(a = 1.0, b = 2.0) 2
4.0
true false
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

// However a copy is got, changing it leaves the const as it was.
TEST(aConstStructsCopyChangesAlone) {
    const ProgramRun run = buildAndRun("constantStructCopies", R"(Counter := struct
    n: i64
    up(mut self) := self.n += 1
Game := struct
    score: Counter
const zero := Counter(0)
const fresh := Game(zero)
for i in 1 .. 2 do
    c := zero
    c.up()
    print(c, zero)
game := Game(Counter(7))
game.score = zero
game.score.up()
inner := fresh.score
inner.up()
print(game, inner, fresh, zero)
add(mut counters: List[Counter], keep c: Counter) :=
    c.up()
    counters.append(c)
counters := [zero, zero]
add(counters, zero)
for c in mut counters do c.n += 5
print(counters, zero)
const ends := (Counter(1), Counter(2))
a, b := ends
a.up()
a, b = b, a
b.up()
print(a, b, ends)
)");
    CHECK_EQUAL(run.output, R"(Counter(n = 1) Counter(n = 0)
Counter(n = 1) Counter(n = 0)
Game(score = Counter(n = 1)) Counter(n = 1) Game(score = Counter(n = 0)) Counter(n = 0)
[Counter(n = 5), Counter(n = 5), Counter(n = 6)] Counter(n = 0)
Counter(n = 2) Counter(n = 3) (Counter(n = 1), Counter(n = 2))
)");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}

TEST(aConstRunsAsItsNumber) {
    const ProgramRun run = buildAndRun("constants", R"(print(fall(2.0))
fall(t: f32) -> f32 := 0.5 * g * t^2
const g := 9.81
const big := 2^100
print(big // 2^90)
area(r: f64) -> f64 :=
    const κ := 3.141592653589793
    return κ * r^2
print(area(1.0))
)");
    CHECK_EQUAL(run.output, "19.62\n1024\n3.141592653589793\n");
    CHECK_EQUAL(run.errors, "");
    CHECK_EQUAL(run.exitCode, 0);
}
