#include "test.h"

#include "build_helpers.h"
#include "machine_code.h"

#include "runtime/stack_table.h"

#include <llvm/ADT/StringExtras.h>
#include <llvm/Object/COFF.h>
#include <llvm/Object/ObjectFile.h>
#include <llvm/Support/MemoryBuffer.h>

#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

// The table a program names its call stack from: written by the compiler after codegen, from LLVM's line tables, and
// looked up by return address (docs/research/CALL_STACK.md).

namespace {

using runtime::noFrame;
using runtime::StackTable;

// A stack line as the test shows it: the function, then the file without its folder, line and column.
std::string describeFrame(const StackTable* table, unsigned int index) {
    const runtime::StackFrame& frame = runtime::stackFrames(table)[index];
    const char* texts = runtime::stackTexts(table);
    const std::string name(texts + frame.name, frame.nameLength);
    const std::string file(texts + frame.file, frame.fileLength);
    return std::format("{} {}:{}:{}", name.empty() ? "(script)" : name,
                       std::filesystem::path(file).filename().generic_string(), frame.line, frame.column);
}

// The frame and the frames of the calls that inlined it, innermost first.
std::string describeChain(const StackTable* table, unsigned int index) {
    std::string chain;
    for (; index != noFrame; index = runtime::stackFrames(table)[index].caller) {
        chain += (chain.empty() ? "" : " <- ") + describeFrame(table, index);
    }
    return chain;
}

struct Section {
    llvm::ArrayRef<std::uint8_t> bytes;
    std::uint64_t relativeAddress = 0;
};

std::optional<Section> sectionOf(const llvm::object::COFFObjectFile& program, llvm::StringRef name) {
    for (const llvm::object::SectionRef& section : program.sections()) {
        if (llvm::cantFail(section.getName()) == name) {
            const llvm::StringRef contents = llvm::cantFail(section.getContents());
            return Section{.bytes = llvm::arrayRefFromStringRef(contents),
                           .relativeAddress = section.getAddress() - program.getImageBase()};
        }
    }
    return std::nullopt;
}

// Every call in the program's code, named from its table by the return address, as a run-time error will.
std::set<std::string> namedCalls(const std::filesystem::path& executable) {
    auto buffer = llvm::MemoryBuffer::getFile(executable.string());
    if (!buffer) {
        return {"(no program)"};
    }
    std::unique_ptr<llvm::object::ObjectFile> file =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile((*buffer)->getMemBufferRef()));
    const auto* program = llvm::cast<llvm::object::COFFObjectFile>(file.get());
    const std::optional<Section> table = sectionOf(*program, runtime::stackTableSection);
    const std::optional<Section> code = sectionOf(*program, ".text");
    if (!table || !code) {
        return {"(no table or no code)"};
    }
    const auto* stackTable = reinterpret_cast<const StackTable*>(table->bytes.data());
    const Disassembler disassembler;
    std::set<std::string> calls;
    std::uint64_t offset = 0;
    while (offset < code->bytes.size()) {
        const std::optional<Disassembler::Decoded> decoded = disassembler.decode(code->bytes, offset);
        if (!decoded) {
            ++offset;
            continue;
        }
        offset += decoded->size;
        if (decoded->description->isCall()) {
            const auto returnAddress = static_cast<unsigned int>(code->relativeAddress + offset);
            const unsigned int frame = runtime::caracalStackFrame(stackTable, returnAddress - 1);
            if (frame != noFrame) {
                calls.insert(describeChain(stackTable, frame));
            }
        }
    }
    return calls;
}

// `fib(n - 1)` at 3:12, `fib(n - 2)` at 3:25, `fib(i)` at 6:32, `step` at 8:7. At -O2 step, called once, is inlined
// into the script's lines.
const std::string callingProgram = R"(fib(n: i64) -> i64 :=
    if n < 2 then return n
    return fib(n - 1) + fib(n - 2)
step(n: i64) -> i64 :=
    total := 0
    for i in 0 ..< n do total += fib(i)
    return total
print(step(10))
)";

// Two functions, at 0x1000 with rows at 0 and 0x10, and at 0x2000 with one row; two frames.
std::vector<unsigned int> handMadeTable() {
    const runtime::StackFrame frame = {};
    std::vector<unsigned int> words = {2, 3, 2, 0, 0x1000, 0x20, 0, 2, 0x2000, 0x10, 2, 1, 0, 0, 0x10, 1, 0, 1};
    words.resize(words.size() + 2 * sizeof(frame) / sizeof(unsigned int), 0);
    return words;
}

} // namespace

TEST(aLookupFindsTheRowAnAddressIsIn) {
    const std::vector<unsigned int> words = handMadeTable();
    const auto* table = reinterpret_cast<const StackTable*>(words.data());
    CHECK_EQUAL(runtime::caracalStackFrame(table, 0x0FFF), noFrame);
    CHECK_EQUAL(runtime::caracalStackFrame(table, 0x1000), 0u);
    CHECK_EQUAL(runtime::caracalStackFrame(table, 0x100F), 0u);
    CHECK_EQUAL(runtime::caracalStackFrame(table, 0x1010), 1u);
    CHECK_EQUAL(runtime::caracalStackFrame(table, 0x101F), 1u);
    CHECK_EQUAL(runtime::caracalStackFrame(table, 0x1020), noFrame);
    CHECK_EQUAL(runtime::caracalStackFrame(table, 0x2005), 1u);
    CHECK_EQUAL(runtime::caracalStackFrame(table, 0x2010), noFrame);
}

TEST(everyCallIsNamedFromTheProgramsTable) {
    const Built built = build("stackTable0", callingProgram, 0);
    REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
    const std::set<std::string> calls = namedCalls(built.executable);
    for (const char* call :
         {"fib program.car:3:12", "fib program.car:3:25", "step program.car:6:32", "(script) program.car:8:7"}) {
        CHECK(calls.contains(call));
    }
}

TEST(anInlinedCallIsNamedWithTheCallThatInlinedIt) {
    const Built built = build("stackTable2", callingProgram, 2);
    REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
    const std::set<std::string> calls = namedCalls(built.executable);
    CHECK(calls.contains("step program.car:6:32 <- (script) program.car:8:7"));
    CHECK(calls.contains("fib program.car:3:12"));
}
