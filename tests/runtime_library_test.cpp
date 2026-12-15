#include "test.h"

#include "build_helpers.h"

#include <llvm/Object/ObjectFile.h>
#include <llvm/Support/MemoryBuffer.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// What a program takes from the runtime's machine code (docs/architecture/runtime.md): calls LLVM may make once, and
// only the code the program uses.

namespace {

// How many places in a program's object name the function: its calls, as nothing takes a runtime function's address.
int callsOf(const std::string& function, const std::filesystem::path& objectPath) {
    auto buffer = llvm::MemoryBuffer::getFile(objectPath.string());
    REQUIRE(static_cast<bool>(buffer));
    std::unique_ptr<llvm::object::ObjectFile> object =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile((*buffer)->getMemBufferRef()));
    int calls = 0;
    for (const llvm::object::SectionRef& section : object->sections()) {
        for (const llvm::object::RelocationRef& relocation : section.relocations()) {
            calls += llvm::cantFail(relocation.getSymbol()->getName()) == function ? 1 : 0;
        }
    }
    return calls;
}

// The bytes of its sections, not of the file, which rounds each section up to 512 and so hides small differences.
std::uintmax_t programSize(const std::string& testName, const std::string& source) {
    const Built built = build(testName, source);
    REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
    auto buffer = llvm::MemoryBuffer::getFile(built.executable.string());
    REQUIRE(static_cast<bool>(buffer));
    std::unique_ptr<llvm::object::ObjectFile> program =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile((*buffer)->getMemBufferRef()));
    std::uintmax_t bytes = 0;
    for (const llvm::object::SectionRef& section : program->sections()) {
        bytes += section.getSize();
    }
    return bytes;
}

// The table of powers of ten the shortest digits need: 617 entries of 16 bytes.
constexpr std::uintmax_t powersOfTenBytes = 617 * 16;

} // namespace

// LLVM can't see into machine code, so it is told that the same number in gives the same number out: what is written
// twice is worked out once, and `cos(angle)` in a loop before the loop.
TEST(aMathsFunctionOfTheSameNumberIsWorkedOutOnce) {
    const Built built = build("mathsOnce", R"(x := 0.7
print(sin(x) + sin(x))
print(x^1.7 + x^1.7)
n := 5
print(x^n + x^n)
sum := 0.0
for i in 0 ..< 1000 do sum += i * cos(x)
print(sum + cos(x))
)");
    REQUIRE_EQUAL(built.messages, std::vector<std::string>{});
    const std::filesystem::path object = built.executable.parent_path() / "program.obj";
    CHECK_EQUAL(callsOf("caracalSine", object), 1);
    CHECK_EQUAL(callsOf("caracalPower", object), 1);
    CHECK_EQUAL(callsOf("caracalPowerWhole", object), 1);
    CHECK_EQUAL(callsOf("caracalCosine", object), 1);
}

// `width` on whole numbers and bools brings no decimal printing, and `decimals` no table of powers of ten, which only
// the shortest digits need.
TEST(aProgramCarriesOnlyThePrintingItUses) {
    const std::uintmax_t shortest = programSize("carriesShortest", "x := 2.5\nprint(x, width = 6)\n");
    const std::uintmax_t fixed = programSize("carriesFixed", "x := 2.5\nprint(x, width = 6, decimals = 2)\n");
    const std::uintmax_t whole = programSize("carriesWhole", "n := 2\nprint(n, true, width = 6)\n");
    CHECK(whole + powersOfTenBytes < shortest);
    CHECK(fixed + powersOfTenBytes < shortest + 2048);
    CHECK(whole < fixed);
}

// Each function is a piece of its own for the linker: a sine brings no cosine.
TEST(aProgramCarriesOnlyTheMathsItUses) {
    const std::uintmax_t sine = programSize("carriesSine", "x := 2.5\nprint(sin(x))\n");
    const std::uintmax_t both = programSize("carriesBoth", "x := 2.5\nprint(sin(x) + cos(x))\n");
    CHECK(sine < both);
}
