#include "test.h"

#include "codegen/link.h"
#include "nearest_maths_helpers.h"
#include "process_helpers.h"
#include "runtime/machine_code.h"
#include "tests/nearest_maths.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>

// The sines and cosines programs carry come twice, with fused multiply-adds (FMA) and without, and the processor
// decides while the program runs (docs/architecture/runtime.md). A program only ever runs the one its processor takes,
// so here the machine code clang made is loaded into the tests, where both can be called.

namespace {

constexpr std::array<const char*, 4> functions = {"caracalSine", "caracalCosine", "caracalSineF32", "caracalCosineF32"};

// What `caracalFusedAnswer` holds (src/runtime/processor.h).
constexpr int notAsked = 0;
constexpr int fuses = 1;
constexpr int fusesNot = -1;

// The runtime's sines and cosines as a library of functions Windows can load.
class LoadedMaths {
public:
    explicit LoadedMaths(const std::string& testName) {
        const std::filesystem::path folder = freshFolder(testName);
        const std::filesystem::path library = folder / "runtime.lib";
        const std::filesystem::path loadable = folder / "maths.dll";
        std::ofstream(library, std::ios::binary)
            .write(reinterpret_cast<const char*>(runtime::machineCodeLibrary().data()),
                   static_cast<std::streamsize>(runtime::machineCodeLibrary().size()));
        // The options go in as lld reads them, beside the files. `_fltused`, a mark code with decimals asks for, is a
        // program's own to define; any address does.
        codegen::LinkJob job = {.inputs = {library, "/dll", "/alternatename:_fltused=caracalFusedAnswer",
                                           "/export:caracalFusedAnswer,DATA"},
                                .executable = loadable,
                                .entry = "caracalSine",
                                .stackMegabytes = 1};
        for (const std::string name : functions) {
            for (const char* ending : {"", "Fused", "Unfused"}) {
                job.inputs.emplace_back("/export:" + name + ending);
            }
        }
        diagnostics::Collector collector;
        const bool linked = codegen::link(job, collector);
        for (const diagnostics::Diagnostic& message : collector.sorted()) {
            CHECK_EQUAL(message.message, "");
        }
        REQUIRE(linked);
        // Without this flag Windows would call the entry, which is no DllMain.
        module = LoadLibraryExW(loadable.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
        REQUIRE(module != nullptr);
    }
    ~LoadedMaths() {
        FreeLibrary(module);
    }
    LoadedMaths(const LoadedMaths&) = delete;
    LoadedMaths& operator=(const LoadedMaths&) = delete;

    template <typename Thing>
    Thing* find(const std::string& name) const {
        void* place = reinterpret_cast<void*>(GetProcAddress(module, name.c_str()));
        REQUIRE(place != nullptr);
        return reinterpret_cast<Thing*>(place);
    }

    void checkAllNearest(const std::string& ending) const {
        const auto check = [&](const std::string& name, const auto& rows) {
            using Decimal = decltype(rows[0].x);
            auto* function = find<Decimal(Decimal)>(name + ending);
            checkNearest(name + ending, rows, [&](Decimal x, Decimal) { return function(x); });
        };
        check("caracalSine", sineAnswers);
        check("caracalCosine", cosineAnswers);
        check("caracalSineF32", sineAnswersF32);
        check("caracalCosineF32", cosineAnswersF32);
    }

private:
    HMODULE module = nullptr;
};

// While it lives, the function gives back its argument: its first instruction is a return.
class GivesItsArgument {
public:
    explicit GivesItsArgument(unsigned char* code) : code(code), before(*code) {
        write(0xC3);
    }
    ~GivesItsArgument() {
        write(before);
    }
    GivesItsArgument(const GivesItsArgument&) = delete;
    GivesItsArgument& operator=(const GivesItsArgument&) = delete;

private:
    void write(unsigned char instruction) {
        DWORD protection = 0;
        VirtualProtect(code, 1, PAGE_EXECUTE_READWRITE, &protection);
        *code = instruction;
        VirtualProtect(code, 1, protection, &protection);
        FlushInstructionCache(GetCurrentProcess(), code, 1);
    }

    unsigned char* code;
    unsigned char before;
};

double ofOne(const LoadedMaths& maths, const std::string& name) {
    return name.contains("F32") ? maths.find<float(float)>(name)(1.0F) : maths.find<double(double)>(name)(1.0);
}

} // namespace

TEST(sinesWithoutFmaAreTheNearest) {
    LoadedMaths("sinesUnfused").checkAllNearest("Unfused");
}

TEST(sinesWithFmaAreTheNearest) {
    // A processor from before about 2013 can't run them, and never does.
    if (__builtin_cpu_supports("fma")) {
        LoadedMaths("sinesFused").checkAllNearest("Fused");
    }
}

// The bits are the same either way, so only this shows which one ran: the one with FMA is made to give back its
// argument. That also lets the test pass on a processor without FMA.
TEST(aSineRunsWithFmaWhereTheProcessorHasIt) {
    const LoadedMaths maths("sinesChosen");
    int* answer = maths.find<int>("caracalFusedAnswer");
    for (const std::string name : functions) {
        const GivesItsArgument changed(maths.find<unsigned char>(name + "Fused"));
        *answer = fuses;
        CHECK_EQUAL(ofOne(maths, name), 1.0);
        *answer = fusesNot;
        CHECK_EQUAL(ofOne(maths, name), ofOne(maths, name + "Unfused"));
    }
}

// Asked once, at the first sine; GCC's own way of asking is what it is held to.
TEST(theProcessorIsAskedAtTheFirstSine) {
    const LoadedMaths maths("processorAsked");
    int* answer = maths.find<int>("caracalFusedAnswer");
    CHECK_EQUAL(*answer, notAsked);
    ofOne(maths, "caracalSine");
    CHECK_EQUAL(*answer, __builtin_cpu_supports("fma") ? fuses : fusesNot);
}
