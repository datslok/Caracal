#include "test.h"

#include "build_helpers.h"

#include <llvm-c/Target.h>
#include <llvm/BinaryFormat/COFF.h>
#include <llvm/MC/MCAsmInfo.h>
#include <llvm/MC/MCContext.h>
#include <llvm/MC/MCDisassembler/MCDisassembler.h>
#include <llvm/MC/MCInst.h>
#include <llvm/MC/MCInstrInfo.h>
#include <llvm/MC/MCRegisterInfo.h>
#include <llvm/MC/MCSubtargetInfo.h>
#include <llvm/MC/MCTargetOptions.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Object/COFF.h>
#include <llvm/Object/ObjectFile.h>
#include <llvm/Support/Endian.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Triple.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Windows walks a stack by each function's unwind entry in .pdata (docs/research/CALL_STACK.md). LLVM writes one for
// a function that can't throw only when it has `uwtable`. Only a leaf may go without: a function that calls nothing
// and never moves the stack pointer, whose return address the walk then finds right at the stack's top
// (learn.microsoft.com, "x64 exception handling").

namespace {

// Where a function starts in the object: its section's number and its offset in that section.
using Place = std::pair<std::int32_t, std::uint32_t>;

// Each .pdata entry is three 32-bit fields, the first the function's start, a relocation against a symbol plus the
// number already written there.
std::vector<Place> unwindStarts(const llvm::object::COFFObjectFile& object) {
    constexpr std::uint64_t entrySize = 12;
    std::vector<Place> starts;
    for (const llvm::object::SectionRef& section : object.sections()) {
        if (llvm::cantFail(section.getName()) != ".pdata") {
            continue;
        }
        const llvm::StringRef contents = llvm::cantFail(section.getContents());
        for (const llvm::object::RelocationRef& relocation : section.relocations()) {
            if (relocation.getOffset() % entrySize != 0) {
                continue;
            }
            const llvm::object::COFFSymbolRef symbol = object.getCOFFSymbol(*relocation.getSymbol());
            const std::uint32_t added =
                llvm::support::endian::read32le(contents.data() + static_cast<std::size_t>(relocation.getOffset()));
            starts.emplace_back(symbol.getSectionNumber(), symbol.getValue() + added);
        }
    }
    return starts;
}

// LLVM's x86 disassembler, telling a leaf from a function that needs an unwind entry.
class LeafCheck {
public:
    LeafCheck() {
        LLVMInitializeX86TargetInfo();
        LLVMInitializeX86TargetMC();
        LLVMInitializeX86Disassembler();
        std::string error;
        const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, error);
        if (!target) {
            throw std::logic_error("no x86 target: " + error);
        }
        registers.reset(target->createMCRegInfo(triple));
        assembly.reset(target->createMCAsmInfo(*registers, triple, llvm::MCTargetOptions()));
        subtarget.reset(target->createMCSubtargetInfo(triple, "", ""));
        instructions.reset(target->createMCInstrInfo());
        context = std::make_unique<llvm::MCContext>(triple, *assembly, *registers, *subtarget);
        disassembler.reset(target->createMCDisassembler(*subtarget, *context));
        for (unsigned reg = 1; reg < registers->getNumRegs(); ++reg) {
            if (llvm::StringRef(registers->getName(reg)) == "RSP") {
                stackPointer = reg;
            }
        }
    }

    // Calls nothing and never changes the stack pointer; returning, which pops the return address, aside.
    bool isLeaf(llvm::ArrayRef<std::uint8_t> code) const {
        std::uint64_t offset = 0;
        while (offset < code.size()) {
            llvm::MCInst instruction;
            std::uint64_t size = 0;
            if (disassembler->getInstruction(instruction, size, code.slice(offset), offset, llvm::nulls()) !=
                llvm::MCDisassembler::Success) {
                return false;
            }
            offset += size;
            const llvm::MCInstrDesc& description = instructions->get(instruction.getOpcode());
            if (description.isReturn()) {
                continue;
            }
            if (description.isCall() || description.hasImplicitDefOfPhysReg(stackPointer, registers.get())) {
                return false;
            }
            for (unsigned operand = 0; operand < description.getNumDefs(); ++operand) {
                const llvm::MCOperand& defined = instruction.getOperand(operand);
                if (defined.isReg() && registers->isSubRegisterEq(stackPointer, defined.getReg())) {
                    return false;
                }
            }
        }
        return true;
    }

private:
    const llvm::Triple triple{"x86_64-pc-windows-msvc"};
    std::unique_ptr<llvm::MCRegisterInfo> registers;
    std::unique_ptr<llvm::MCAsmInfo> assembly;
    std::unique_ptr<llvm::MCSubtargetInfo> subtarget;
    std::unique_ptr<llvm::MCInstrInfo> instructions;
    std::unique_ptr<llvm::MCContext> context;
    std::unique_ptr<llvm::MCDisassembler> disassembler;
    unsigned stackPointer = 0;
};

struct Function {
    std::string name;
    Place start;
};

// The object's functions, ordered by place, so each ends where the next in its section starts.
std::vector<Function> functionsOf(const llvm::object::COFFObjectFile& object) {
    std::vector<Function> functions;
    for (const llvm::object::SymbolRef& reference : object.symbols()) {
        const llvm::object::COFFSymbolRef symbol = object.getCOFFSymbol(reference);
        if (symbol.getComplexType() == llvm::COFF::IMAGE_SYM_DTYPE_FUNCTION && symbol.getSectionNumber() > 0) {
            functions.push_back({.name = llvm::cantFail(reference.getName()).str(),
                                 .start = {symbol.getSectionNumber(), symbol.getValue()}});
        }
    }
    std::ranges::sort(functions, {}, &Function::start);
    return functions;
}

llvm::ArrayRef<std::uint8_t> codeOf(const llvm::object::COFFObjectFile& object, const std::vector<Function>& functions,
                                    std::size_t index) {
    const Place start = functions[index].start;
    const llvm::object::coff_section* section = llvm::cantFail(object.getSection(start.first));
    llvm::ArrayRef<std::uint8_t> contents;
    llvm::cantFail(object.getSectionContents(section, contents));
    std::size_t end = contents.size();
    if (index + 1 < functions.size() && functions[index + 1].start.first == start.first) {
        end = functions[index + 1].start.second;
    }
    return contents.slice(start.second, end - start.second);
}

// The names of the object's functions that have no unwind entry but need one.
std::vector<std::string> functionsWithoutUnwinding(const std::filesystem::path& objectPath) {
    auto buffer = llvm::MemoryBuffer::getFile(objectPath.string());
    if (!buffer) {
        return {"(no object file)"};
    }
    std::unique_ptr<llvm::object::ObjectFile> file =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile((*buffer)->getMemBufferRef()));
    const auto* object = llvm::cast<llvm::object::COFFObjectFile>(file.get());
    const std::vector<Place> starts = unwindStarts(*object);
    const std::vector<Function> functions = functionsOf(*object);
    if (functions.empty()) {
        return {"(no functions found)"};
    }
    const LeafCheck leaves;
    std::vector<std::string> missing;
    for (std::size_t index = 0; index < functions.size(); ++index) {
        const bool hasEntry = std::ranges::find(starts, functions[index].start) != starts.end();
        if (!hasEntry && !leaves.isLeaf(codeOf(*object, functions, index))) {
            missing.push_back(functions[index].name);
        }
    }
    return missing;
}

// Functions calling each other, one calling itself, a leaf and a run-time error, so none is inlined away entirely at
// -O2 and the runtime's own functions are in the object too.
const std::string callingProgram = R"(fib(n: i64) -> i64 :=
    if n < 2: return n
    return fib(n - 1) + fib(n - 2)
grow(x: i64) := x * 1000000007
step(n: i64) -> i64 :=
    total := 0
    for i in 0 ..< n: total += grow(fib(i))
    return total
print(step(10))
print(2.5)
)";

} // namespace

TEST(everyFunctionHasAnUnwindEntry) {
    for (const int optimize : {0, 2}) {
        const Built built = build("unwind" + std::to_string(optimize), callingProgram, optimize);
        REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
        CHECK_EQUAL(functionsWithoutUnwinding(built.executable.parent_path() / "program.obj"),
                    std::vector<std::string>{});
    }
}

// The leaf rule above, on machine code written by hand: only the first is a leaf.
TEST(theLeafCheckKnowsALeaf) {
    const LeafCheck leaves;
    const std::vector<std::uint8_t> returnOnly = {0xC3};
    const std::vector<std::uint8_t> movesTheStack = {0x48, 0x83, 0xEC, 0x08, 0x48, 0x83, 0xC4, 0x08, 0xC3};
    const std::vector<std::uint8_t> pushesAndPops = {0x53, 0x5B, 0xC3};
    const std::vector<std::uint8_t> calls = {0xE8, 0x00, 0x00, 0x00, 0x00, 0xC3};
    CHECK(leaves.isLeaf(returnOnly));
    CHECK(!leaves.isLeaf(movesTheStack));
    CHECK(!leaves.isLeaf(pushesAndPops));
    CHECK(!leaves.isLeaf(calls));
}
