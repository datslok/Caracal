#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "program_text.h"

#include <string>
#include <vector>

// `const`: a number with a name, worked out while compiling; it acts exactly as the number written in its place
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

// How many instructions the program's functions hold, and how many written numbers.
std::string programSize(const std::string& text) {
    const program::Program& program = runFrontEnd(text, Through::check)->program;
    std::size_t instructions = 0;
    for (const program::Function& function : program.functions) {
        instructions += function.instructions.size();
    }
    return std::to_string(instructions) + " instructions, " + std::to_string(program.integers.size()) +
           " whole numbers, " + std::to_string(program.decimals.size()) + " decimals";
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
