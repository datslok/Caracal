#include "test.h"

#include "build_helpers.h"

#include <llvm/DebugInfo/DIContext.h>
#include <llvm/DebugInfo/DWARF/DWARFContext.h>
#include <llvm/DebugInfo/DWARF/DWARFDie.h>
#include <llvm/Object/ObjectFile.h>
#include <llvm/Support/MemoryBuffer.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

// Lowering hands LLVM each function's and call's place in the source, as line tables (DWARF, written into the
// object), so the compiler can read them back after codegen and build a run-time error's call stack
// (docs/research/CALL_STACK.md).

namespace {

// A line and a column, or a function's name with the line and column of the call it was inlined at.
using LineColumn = std::pair<std::uint32_t, std::uint32_t>;
using InlinedCall = std::tuple<std::string, std::uint32_t, std::uint32_t>;

struct LineTables {
    std::set<LineColumn> rows;
    std::set<std::string> files;
    std::set<std::string> functions;
    std::set<InlinedCall> inlinedCalls;
    bool found = false;
};

void readUnit(llvm::DWARFContext& context, llvm::DWARFUnit& unit, LineTables& tables) {
    if (const llvm::DWARFDebugLine::LineTable* lines = context.getLineTableForUnit(&unit)) {
        tables.found = true;
        for (const llvm::DWARFDebugLine::Row& row : lines->Rows) {
            if (!row.EndSequence) {
                tables.rows.emplace(row.Line, row.Column);
            }
        }
        for (std::uint64_t index = 0; index < lines->Prologue.FileNames.size(); ++index) {
            std::string name;
            if (lines->Prologue.getFileNameByIndex(index, "", llvm::DILineInfoSpecifier::FileLineInfoKind::RawValue,
                                                   name)) {
                tables.files.insert(name);
            }
        }
    }
    // Reading the unit's first entry reads them all, which dies() alone doesn't.
    unit.getUnitDIE(false);
    for (const llvm::DWARFDebugInfoEntry& entry : unit.dies()) {
        const llvm::DWARFDie die(&unit, &entry);
        const char* name = die.getName(llvm::DINameKind::ShortName);
        if (die.getTag() == llvm::dwarf::DW_TAG_subprogram) {
            tables.functions.insert(name ? name : "");
        } else if (die.getTag() == llvm::dwarf::DW_TAG_inlined_subroutine) {
            std::uint32_t file = 0;
            std::uint32_t line = 0;
            std::uint32_t column = 0;
            std::uint32_t discriminator = 0;
            die.getCallerFrame(file, line, column, discriminator);
            tables.inlinedCalls.emplace(name ? name : "", line, column);
        }
    }
}

LineTables lineTablesOf(const std::filesystem::path& objectPath) {
    LineTables tables;
    auto buffer = llvm::MemoryBuffer::getFile(objectPath.string());
    if (!buffer) {
        return tables;
    }
    std::unique_ptr<llvm::object::ObjectFile> object =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile((*buffer)->getMemBufferRef()));
    std::unique_ptr<llvm::DWARFContext> context = llvm::DWARFContext::create(*object);
    for (const std::unique_ptr<llvm::DWARFUnit>& unit : context->compile_units()) {
        readUnit(*context, *unit, tables);
    }
    return tables;
}

std::vector<std::string> debugSectionsOf(const std::filesystem::path& executable) {
    auto buffer = llvm::MemoryBuffer::getFile(executable.string());
    if (!buffer) {
        return {"(no program)"};
    }
    std::unique_ptr<llvm::object::ObjectFile> program =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile((*buffer)->getMemBufferRef()));
    std::vector<std::string> names;
    for (const llvm::object::SectionRef& section : program->sections()) {
        const llvm::StringRef name = llvm::cantFail(section.getName());
        if (name.starts_with(".debug")) {
            names.push_back(name.str());
        }
    }
    return names;
}

// Calls at known places: `fib(n - 1)` at 3:12, `fib(n - 2)` at 3:25, `grow` at 7:34, `fib(i)` at 7:39, `step` at 9:7.
const std::string callingProgram = R"(fib(n: i64) -> i64 :=
    if n < 2 then return n
    return fib(n - 1) + fib(n - 2)
grow(x: i64) := x * 1000000007
step(n: i64) -> i64 :=
    total := 0
    for i in 0 ..< n do total += grow(fib(i))
    return total
print(step(10))
)";

} // namespace

TEST(everyCallHasItsPlaceInTheLineTables) {
    const Built built = build("debugLocations0", callingProgram, 0);
    REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
    const LineTables tables = lineTablesOf(built.executable.parent_path() / "program.obj");
    REQUIRE(tables.found);
    for (const LineColumn& call :
         {LineColumn{3, 12}, LineColumn{3, 25}, LineColumn{7, 34}, LineColumn{7, 39}, LineColumn{9, 7}}) {
        CHECK(tables.rows.contains(call));
    }
    // The script's lines have no name: what the stack calls them is stack-print's question.
    CHECK_EQUAL(tables.functions, (std::set<std::string>{"", "fib", "grow", "step"}));
    // The file is named as the compiler's messages name it.
    CHECK_EQUAL(tables.files, std::set<std::string>{built.source.generic_string()});
}

TEST(anInlinedCallKeepsItsPlace) {
    const Built built = build("debugLocations2", callingProgram, 2);
    REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
    const LineTables tables = lineTablesOf(built.executable.parent_path() / "program.obj");
    REQUIRE(tables.found);
    CHECK(tables.inlinedCalls.contains(InlinedCall{"grow", 7, 34}));
}

// lld leaves the line tables out of the program unless asked: the program carries only the table made from them.
TEST(theProgramCarriesNoDwarf) {
    const Built built = build("debugLocationsProgram", callingProgram, 2);
    REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
    CHECK_EQUAL(debugSectionsOf(built.executable), std::vector<std::string>{});
}
