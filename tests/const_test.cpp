#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "program_text.h"

#include <string>
#include <vector>

// `const`: a number or a tuple with a name, worked out while compiling; it acts exactly as if written in its place
// (docs/design/syntax.md).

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

// A function's own const (the user's choice, docs/design/syntax.md).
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

// A tuple of numbers, `true`, `false` and other consts acts as it would written in its place (docs/design/syntax.md).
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

// A number read out of a written tuple stays a written number (the user's go, docs/design/syntax.md).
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
