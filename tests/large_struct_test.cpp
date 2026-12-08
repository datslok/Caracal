#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "lower/lower.h"

#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <format>
#include <string>
#include <vector>

// Large structs, passed by address (docs/architecture/large-structs.md): nothing in Caracal shows which structs are
// large, so each program here runs with every struct by address, with the default, and with none.

namespace {

constexpr int never = 1 << 20;

const std::string world = R"(Row := struct
    a: f64
    b: f64
    c: f64
    d: f64
    bump(self: mut) -> Row :=
        self.a += 1
        return self
    add(self: mut, other: Row) :=
        self.a += other.a
        self.b += other.a

World := struct
    first: Row
    second: Row
    ready: bool = true
    count: u8 = 3
    grow(self: mut) -> i64 :=
        self.first.a += 100
        self.second.a += 100
        return 1
    take(self: mut, row: Row) :=
        self.first = Row(0, 0, 0, 0)
        self.second = row

filled(a: f64) := Row(a, a, a, a)
fresh() := World(filled(1), filled(2))

)";

// What the program prints, the same however its structs are passed.
std::string outputOf(const std::string& testName, const std::string& source) {
    std::vector<std::string> outputs;
    for (const int bytes : {0, lower::Options{}.largestValueBytes, never}) {
        for (const int optimize : {0, 2}) {
            pipeline::Settings settings;
            settings.lower.largestValueBytes = bytes;
            settings.lower.largestValueNumbers = bytes == never ? never : lower::Options{}.largestValueNumbers;
            settings.codegen.optimize = optimize;
            const Built built = buildWith(std::format("{}{}O{}", testName, bytes, optimize), source, settings);
            CHECK_EQUAL(built.messages, Lines{});
            if (!built.succeeded) {
                return "(not built)";
            }
            const ProgramRun run = runProgram(built.executable);
            CHECK_EQUAL(run.exitCode, 0);
            outputs.push_back(run.output);
            CHECK_EQUAL(outputs.back(), outputs.front());
        }
    }
    return outputs.front();
}

// How a function of the program came out in LLVM's code, before its optimiser.
struct Lowered {
    int addresses = 0;
    int values = 0;
    int copies = 0;
};

Lowered lowered(const std::string& source, const std::string& name) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(source);
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::LoweredProgram program =
        lower::lowerProgram(front->program, front->files, front->names, lower::Options{}, context);
    Lowered result;
    for (const llvm::Function& function : *program.module) {
        if (function.getSubprogram() == nullptr || function.getSubprogram()->getName() != name) {
            continue;
        }
        for (const llvm::Argument& argument : function.args()) {
            (argument.getType()->isPointerTy() ? result.addresses : result.values) += 1;
        }
        for (const llvm::Instruction& instruction : llvm::instructions(function)) {
            result.copies += llvm::isa<llvm::MemCpyInst>(instruction) ? 1 : 0;
        }
    }
    return result;
}

} // namespace

// A look at a large struct is its address, and so is handing it on; a small one travels as its numbers.
TEST(aLargeStructIsLookedAtWithoutACopy) {
    const std::string source = R"(Vec2 := struct
    x: f64
    y: f64
Row := struct
    a: Vec2
    b: Vec2
    c: Vec2
Grid := struct
    top: Row
    low: Row

Flags := struct
    low: Interval[u8]
    high: Interval[u8]
    on: bool

small(v: Vec2, w: (Vec2, Vec2)) -> f64 := v.x
flags(f: Flags) -> bool := f.on
sum(r: Row) -> f64 := r.a.x + r.b.y + r.c.x
both(r: Row, s: Row) -> f64 := sum(r) + sum(s)
parts(g: Grid) -> f64 := both(g.top, g.low)
lower(g: mut Grid, r: Row) := g.low.a = r.a
change(g: mut Grid) -> f64 := sum(g.low)
apart(r: mut Row, s: Row) := r.a = s.b
disjoint(g: mut Grid) := apart(g.top, g.low)
overlapping(g: mut Grid) := lower(g, g.low)
chosen(g: Grid, r: Row, first: bool) -> f64 := sum(g.top if first else r)
)";
    CHECK_EQUAL(lowered(source, "small").values, 2);
    // 9 bytes, but 9 numbers.
    CHECK_EQUAL(lowered(source, "flags").addresses, 1);
    CHECK_EQUAL(lowered(source, "sum").addresses, 1);
    for (const std::string name : {"sum", "both", "parts", "change", "disjoint", "chosen"}) {
        CHECK_EQUAL(lowered(source, name).copies, 0);
    }
    // Changed by the call that reads it: the one copy.
    CHECK_EQUAL(lowered(source, "overlapping").copies, 1);
}

// The rule `x + bump(x)` follows, left to right, when a later part of the line changes what an earlier one read.
TEST(aLargeStructReadBeforeAChangeKeepsWhatItWas) {
    const std::string output = outputOf("largeStructOrder", world + R"(pair(w: World, n: i64) := w.first.a + n
rows(r: Row, s: Row) := r.a * 1000 + s.a
w := fresh()
print(pair(w, w.grow()), w.first.a)
print(w.second, w.grow())
r := filled(5)
print(rows(r, r.bump()), rows(r.bump(), r), r.a)
t := (r, r.bump(), r)
print(t[0].a, t[1].a, t[2].a)
print(r == r.bump(), r.a)
)");
    CHECK_EQUAL(output, R"(2.0 101.0
Row(a = 102.0, b = 2.0, c = 2.0, d = 2.0) 1
5006.0 7007.0 7.0
7.0 8.0 8.0
false 9.0
)");
}

// The user's rule: what a call both reads and changes is copied first.
TEST(aLargeStructReadAndChangedByOneCallIsCopiedFirst) {
    const std::string output = outputOf("largeStructOverlap", world + R"(w := fresh()
w.take(w.first)
print(w.first.a, w.second.a)
r := filled(3)
r.add(r)
print(r.a, r.b)
)");
    CHECK_EQUAL(output, "0.0 1.0\n6.0 6.0\n");
}

// The result is written to a place of its own, never over what the function still reads (Zig's trap).
TEST(aLargeStructIsGivenBackToAFreshPlace) {
    const std::string output = outputOf("largeStructResult", world + R"(turned(r: Row) := Row(r.d, r.a, r.b, r.c)
swapped(w: World) := World(w.second, w.first, count = w.count)
same(w: World) := w
inner(w: World) := w.second
down(w: World, n: i64) -> World :=
    if n == 0:
        return w
    return down(swapped(w), n - 1)

r := Row(1, 2, 3, 4)
r = turned(r)
r = turned(turned(r))
r = Row(r.b, r.a, r.d, r.c)
print(r)
w := fresh()
w = swapped(w)
print(w.first.a, w.count)
w = same(w)
w.first = inner(w)
print(w)
print(down(World(filled(8), filled(9)), 1001).first.a, inner(swapped(fresh())).a)
)");
    CHECK_EQUAL(output, R"(Row(a = 3.0, b = 2.0, c = 1.0, d = 4.0)
2.0 3
World(first = Row(a = 1.0, b = 1.0, c = 1.0, d = 1.0), second = Row(a = 1.0, b = 1.0, c = 1.0, d = 1.0), ready = true, count = 3)
9.0 1.0
)");
}

// A part is an address inside the struct it lies in, whose place mustn't be used again while the part is.
TEST(aLargeStructLastsAsLongAsItsParts) {
    const std::string output = outputOf("largeStructParts", world + R"(made(n: i64, a: f64) -> World :=
    if n > 0:
        w := made(n - 1, a + 1)
        w.count = 4
        return w
    return World(filled(a), filled(-a))
rows(r: Row, s: Row, n: i64) -> f64 :=
    if n > 0:
        return rows(r, s, n - 1) + 1
    return r.a * 1000 + s.a
for i in 1 .. 2:
    print(rows(made(i, 1).first, made(i, 5).second, 3))
)");
    CHECK_EQUAL(output, "1997.0\n2996.0\n");
}

TEST(aLargeStructIsCopiedSwappedAndCompared) {
    const std::string output = outputOf("largeStructCopies", world + R"(a := filled(1)
b := filled(2)
a, b = b, a
print(a.a, b.a)
before := a
a.a = 50
print(before.a, a.a, before == a, before == filled(2), before != b and b == filled(1))
w := fresh()
w = World(w.second, w.first)
print(w.first.a, w.second.a, w == fresh())
latest := filled(0)
for i in 1 .. 3:
    next := filled(i -> f64)
    next.add(latest)
    latest = next
print(latest)
first, second := (latest, w.first)
latest = second
print(first.a, second.a, latest.a)
)");
    CHECK_EQUAL(output, R"(2.0 1.0
2.0 50.0 false true true
2.0 1.0 false
Row(a = 6.0, b = 6.0, c = 3.0, d = 3.0)
6.0 2.0 2.0
)");
}

// Structs, large ones passed by address among them: a choice is a value of its own, so changing it or its source later
// changes nothing else.
TEST(choiceOfStructsIsItsOwnValue) {
    const std::string output = outputOf("choiceStructs", R"(Row := struct
    a: f64
    b: f64
    c: f64
    d: f64
    e: f64
    f: f64
filled(a: f64) := Row(a, a, a, a, a, a)
pick(x: Row, y: Row, first: bool) := x if first else y
swapped(x: mut Row, other: Row) :=
    x.a = other.b + 100
    return other

x := filled(1)
y := filled(2)
z := x if x.a > y.a else y
z.a = 50
x, y = (y if y.a > 0 else x), (x if y.a > 0 else y)
print(x.a, y.a, z.a)
for i in 0 .. 2:
    z = x if i == 0 else filled(i) if i == 1 else pick(x, y, false)
    print(z.a, (x if i == 0 else filled(7)).f)
print(swapped(x, x if x.a > 0 else y).a, x.a)
interval := (0 .. 5) if x.a > 0 else (0 ..< 10)
print(5 in interval, 5 in ((0 ..< 5) if x.a > 0 else (0 .. 5)))
)");
    CHECK_EQUAL(output, "2.0 1.0 50.0\n2.0 2.0\n1.0 7.0\n1.0 7.0\n2.0 102.0\ntrue false\n");
}
