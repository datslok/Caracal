#include "test.h"

#include "build_helpers.h"
#include "machine_code.h"

#include <llvm/BinaryFormat/COFF.h>
#include <llvm/Object/Archive.h>
#include <llvm/Object/COFF.h>
#include <llvm/Object/ObjectFile.h>
#include <llvm/Support/Endian.h>
#include <llvm/Support/MemoryBuffer.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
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

// Calls nothing and never changes the stack pointer; returning, which pops the return address, aside.
bool isLeaf(const Disassembler& disassembler, llvm::ArrayRef<std::uint8_t> code) {
    const unsigned stackPointer = disassembler.stackPointer();
    std::uint64_t offset = 0;
    while (offset < code.size()) {
        const std::optional<Disassembler::Decoded> decoded = disassembler.decode(code, offset);
        if (!decoded) {
            return false;
        }
        offset += decoded->size;
        const llvm::MCInstrDesc& description = *decoded->description;
        if (description.isReturn()) {
            continue;
        }
        if (description.isCall() || description.hasImplicitDefOfPhysReg(stackPointer, &disassembler.registers())) {
            return false;
        }
        for (unsigned operand = 0; operand < description.getNumDefs(); ++operand) {
            const llvm::MCOperand& defined = decoded->instruction.getOperand(operand);
            if (defined.isReg() && disassembler.registers().isSubRegisterEq(stackPointer, defined.getReg())) {
                return false;
            }
        }
    }
    return true;
}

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
std::vector<std::string> functionsWithoutUnwinding(const llvm::object::COFFObjectFile& object) {
    const std::vector<Place> starts = unwindStarts(object);
    const std::vector<Function> functions = functionsOf(object);
    if (functions.empty()) {
        return {"(no functions found)"};
    }
    const Disassembler disassembler;
    std::vector<std::string> missing;
    for (std::size_t index = 0; index < functions.size(); ++index) {
        const bool hasEntry = std::ranges::find(starts, functions[index].start) != starts.end();
        if (!hasEntry && !isLeaf(disassembler, codeOf(object, functions, index))) {
            missing.push_back(functions[index].name);
        }
    }
    return missing;
}

std::vector<std::string> functionsWithoutUnwinding(const std::filesystem::path& objectPath) {
    auto buffer = llvm::MemoryBuffer::getFile(objectPath.string());
    if (!buffer) {
        return {"(no object file)"};
    }
    std::unique_ptr<llvm::object::ObjectFile> file =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile((*buffer)->getMemBufferRef()));
    return functionsWithoutUnwinding(*llvm::cast<llvm::object::COFFObjectFile>(file.get()));
}

// Functions calling each other, one calling itself, a leaf and a run-time error, so none is inlined away entirely at
// -O2 and the runtime's own functions are in the object too.
const std::string callingProgram = R"(fib(n: i64) -> i64 :=
    if n < 2 then return n
    return fib(n - 1) + fib(n - 2)
grow(x: i64) := x * 1000000007
step(n: i64) -> i64 :=
    total := 0
    for i in 0 ..< n do total += grow(fib(i))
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

// The runtime's machine code, made by clang when Caracal was built: clang leaves unwind entries out unless asked
// (docs/research/RUNTIME_OBJECTS.md), and a walk can't pass a function without one.
TEST(theRuntimeLibrarysFunctionsHaveUnwindEntries) {
    auto buffer = llvm::MemoryBuffer::getFile(testLibraries().at(0).string());
    REQUIRE(static_cast<bool>(buffer));
    std::unique_ptr<llvm::object::Archive> archive =
        llvm::cantFail(llvm::object::Archive::create((*buffer)->getMemBufferRef()));
    int members = 0;
    llvm::Error error = llvm::Error::success();
    for (const llvm::object::Archive::Child& child : archive->children(error)) {
        std::unique_ptr<llvm::object::Binary> member = llvm::cantFail(child.getAsBinary());
        const auto* object = llvm::dyn_cast<llvm::object::COFFObjectFile>(member.get());
        REQUIRE(object != nullptr);
        CHECK_EQUAL(functionsWithoutUnwinding(*object), std::vector<std::string>{});
        ++members;
    }
    llvm::cantFail(std::move(error));
    // allocator, windows_pages, decimal_power, desktop_window, picture, print_aligned, print_cell, print_decimal,
    // print_list, print_rows, leak_report, leak_stacks, lists, stack_print, stack_table, trigonometry,
    // trigonometry_fused, trigonometry_unfused, processor, memory and stack_probe.
    CHECK_EQUAL(members, 21);
}

// The leaf rule above, on machine code written by hand: only the first is a leaf.
TEST(theLeafCheckKnowsALeaf) {
    const Disassembler disassembler;
    const std::vector<std::uint8_t> returnOnly = {0xC3};
    const std::vector<std::uint8_t> movesTheStack = {0x48, 0x83, 0xEC, 0x08, 0x48, 0x83, 0xC4, 0x08, 0xC3};
    const std::vector<std::uint8_t> pushesAndPops = {0x53, 0x5B, 0xC3};
    const std::vector<std::uint8_t> calls = {0xE8, 0x00, 0x00, 0x00, 0x00, 0xC3};
    CHECK(isLeaf(disassembler, returnOnly));
    CHECK(!isLeaf(disassembler, movesTheStack));
    CHECK(!isLeaf(disassembler, pushesAndPops));
    CHECK(!isLeaf(disassembler, calls));
}

namespace {

// How many functions a program's object holds, built at -O0, where only an always-inlined function is inlined.
std::size_t functionCountAtO0(const std::string& testName, const std::string& source) {
    const Built built = build(testName, source, 0);
    REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
    auto buffer = llvm::MemoryBuffer::getFile((built.executable.parent_path() / "program.obj").string());
    REQUIRE(static_cast<bool>(buffer));
    std::unique_ptr<llvm::object::ObjectFile> file =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile((*buffer)->getMemBufferRef()));
    return functionsOf(*llvm::cast<llvm::object::COFFObjectFile>(file.get())).size();
}

} // namespace

// The filling in of a left-out default is always inlined, even at -O0: no function of its own is left, so it costs
// no call and the call stack can't show it (docs/design/functions.md).
TEST(aDefaultsFillingInLeavesNoFunction) {
    const std::string definition = "add(x: i64, y: i64 = 1) -> i64 := x + y\n";
    const std::size_t leftOut = functionCountAtO0("fillerInlined", definition + "print(add(2))\n");
    const std::size_t given = functionCountAtO0("fillerAbsent", definition + "print(add(2, 1))\n");
    CHECK_EQUAL(leftOut, given);
}
