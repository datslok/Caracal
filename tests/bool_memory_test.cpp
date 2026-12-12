#include "test.h"

#include "build_helpers.h"
#include "compile_helpers.h"
#include "lower/lower.h"

#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <algorithm>
#include <string>

// A bool in memory is a byte, 0 or 1 (docs/research/BOOLEANS.md): an i1 stored alone leaves seven bits unspecified,
// which copying the memory would copy.

namespace {

const std::string boolsEverywhere = R"(Light := struct
    level: f64
    on: bool
    tint: (bool, u8) = (true, 7)

flipped(light: Light, really: bool) -> Light :=
    return Light(light.level, not light.on) if really else light

counted(inside: Interval[i64]) -> i64 :=
    n := 0
    for i in inside:
        n += 1
    return n

lamp := Light(0.5, true)
off := flipped(lamp, true)
print(off)
lamp.on = false
lamp.tint = (off.on, 9)
print(lamp)
ready := lamp.on or off.tint[0]
print(ready)
marks := [true, false]
marks.append(ready)
marks[1] = not marks[1]
for mark in marks:
    print(mark)
print(marks)
print(counted(0 ..< 3), counted(0 <.. 3), counted(0 .. 3))
points := 10 .. 0 by -5
for p in points:
    print(p, 7 in points)
)";

bool holdsBit(const llvm::Type* type) {
    return type->isIntegerTy(1) || std::ranges::any_of(type->subtypes(), holdsBit);
}

} // namespace

TEST(noBoolIsStoredAsABit) {
    const std::unique_ptr<FrontEnd> front = runFrontEnd(boolsEverywhere);
    REQUIRE_EQUAL(front->collector.errorCount(), 0U);
    llvm::LLVMContext context;
    const lower::LoweredProgram program =
        lower::lowerProgram(front->program, front->files, front->names, lower::Options{}, context);
    int stored = 0;
    for (const llvm::Function& function : *program.module) {
        for (const llvm::Instruction& instruction : llvm::instructions(function)) {
            const llvm::Type* inMemory = nullptr;
            if (const auto* slot = llvm::dyn_cast<llvm::AllocaInst>(&instruction)) {
                inMemory = slot->getAllocatedType();
            } else if (const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction)) {
                inMemory = load->getType();
            } else if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction)) {
                inMemory = store->getValueOperand()->getType();
            }
            stored += inMemory != nullptr && holdsBit(inMemory) ? 1 : 0;
        }
    }
    CHECK_EQUAL(stored, 0);
}

TEST(boolsKeepTheirValuesInMemory) {
    const std::string
        expected =
            "Light(level = 0.5, on = false, tint = (true, 7))\n" "Light(level = 0.5, on = false, tint = " "(false, "
                                                                                                          "9))\n" "true"
                                                                                                                  "\n" "true\ntrue\ntrue" "\n" "[true, " "true, " "true]\n" "3 " "3 " "4" "\n" "10 false\n5 false\n0 false\n";
    const ProgramRun run = buildAndRun("boolsInMemory", boolsEverywhere);
    CHECK_EQUAL(run.exitCode, 0);
    CHECK_EQUAL(run.output, expected);
}
