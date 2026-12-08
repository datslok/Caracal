#include "test.h"

#include "runtime/machine_code.h"

#include <llvm/Object/Archive.h>
#include <llvm/Object/ObjectFile.h>
#include <llvm/Support/MemoryBuffer.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

// The memory helpers programs carry (src/runtime/memory.cpp), built into the tests under these names, as the C library
// has the real ones (tests/CMakeLists.txt).
extern "C" void* testedMemcpy(void* destination, const void* source, std::size_t count);
extern "C" void* testedMemmove(void* destination, const void* source, std::size_t count);

namespace {

// Past two 16-byte blocks and a tail, so every path is taken.
constexpr std::size_t longestCopy = 100;
constexpr std::size_t bufferBytes = 3 * longestCopy;

std::vector<unsigned char> numberedBytes() {
    std::vector<unsigned char> bytes(bufferBytes);
    std::iota(bytes.begin(), bytes.end(), static_cast<unsigned char>(0));
    return bytes;
}

// What the buffer must hold after the copy: the source read whole, then written, every other byte untouched.
std::vector<unsigned char> copiedThroughAnother(std::size_t to, std::size_t from, std::size_t count) {
    const std::vector<unsigned char> before = numberedBytes();
    std::vector<unsigned char> after = before;
    for (std::size_t index = 0; index < count; ++index) {
        after[to + index] = before[from + index];
    }
    return after;
}

} // namespace

TEST(memoryMovesRightHoweverTheTwoOverlap) {
    const std::size_t from = longestCopy;
    int wrong = 0;
    for (std::size_t count = 0; count <= longestCopy; ++count) {
        for (std::size_t to = 0; to <= 2 * longestCopy; ++to) {
            std::vector<unsigned char> bytes = numberedBytes();
            const void* result = testedMemmove(&bytes[to], &bytes[from], count);
            wrong += result == &bytes[to] && bytes == copiedThroughAnother(to, from, count) ? 0 : 1;
        }
    }
    CHECK_EQUAL(wrong, 0);
}

// LLVM may copy a value onto itself, so the same address twice is allowed.
TEST(memoryCopiesApartAndOntoItself) {
    const std::size_t from = longestCopy;
    int wrong = 0;
    for (std::size_t count = 0; count <= longestCopy; ++count) {
        for (const std::size_t to : {from - longestCopy, from, from + longestCopy}) {
            std::vector<unsigned char> bytes = numberedBytes();
            const void* result = testedMemcpy(&bytes[to], &bytes[from], count);
            wrong += result == &bytes[to] && bytes == copiedThroughAnother(to, from, count) ? 0 : 1;
        }
    }
    CHECK_EQUAL(wrong, 0);
}

// LLVM turns a copying loop into a call to memcpy, which inside memcpy itself would never end. Read from the machine
// code programs get: no helper in memory.obj calls anything.
TEST(memoryHelpersNeverCallThemselves) {
    const std::unique_ptr<llvm::MemoryBuffer> library = llvm::MemoryBuffer::getMemBuffer(
        llvm::StringRef(reinterpret_cast<const char*>(runtime::machineCodeLibrary().data()),
                        runtime::machineCodeLibrary().size()),
        "runtime.lib", false);
    const std::unique_ptr<llvm::object::Archive> archive =
        llvm::cantFail(llvm::object::Archive::create(library->getMemBufferRef()));
    std::vector<std::string> functions;
    int calls = 0;
    llvm::Error failure = llvm::Error::success();
    for (const llvm::object::Archive::Child& child : archive->children(failure)) {
        if (llvm::cantFail(child.getName()) != "memory.obj") {
            continue;
        }
        const std::unique_ptr<llvm::object::Binary> binary = llvm::cantFail(child.getAsBinary());
        const auto& object = llvm::cast<llvm::object::ObjectFile>(*binary);
        for (const llvm::object::SymbolRef& symbol : object.symbols()) {
            const std::string name = llvm::cantFail(symbol.getName()).str();
            if (name.starts_with("mem")) {
                functions.push_back(name);
            }
        }
        for (const llvm::object::SectionRef& section : object.sections()) {
            calls += section.isText()
                         ? static_cast<int>(std::distance(section.relocation_begin(), section.relocation_end()))
                         : 0;
        }
    }
    llvm::cantFail(std::move(failure));
    std::ranges::sort(functions);
    CHECK_EQUAL(functions, (std::vector<std::string>{"memcpy", "memmove", "memset"}));
    CHECK_EQUAL(calls, 0);
}
