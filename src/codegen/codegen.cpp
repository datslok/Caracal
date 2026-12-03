#include "codegen/codegen.h"

#include "codegen/link.h"

#include <llvm-c/Target.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/IR/Verifier.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Object/COFFImportFile.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/TargetParser/Triple.h>

#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace codegen {

namespace {

// 64-bit Windows with Microsoft's conventions: __chkstk, CodeView, what lld-link and Windows' debuggers expect
// (docs/research/BACKEND_WINDOWS.md).
constexpr const char* windowsTriple = "x86_64-pc-windows-msvc";

void initialiseX86() {
    static std::once_flag once;
    std::call_once(once, [] {
        LLVMInitializeX86TargetInfo();
        LLVMInitializeX86Target();
        LLVMInitializeX86TargetMC();
        LLVMInitializeX86AsmPrinter();
    });
}

// The machine-code step's level for each -O level, as Clang maps them.
llvm::CodeGenOptLevel codeGenLevel(int optimize) {
    switch (optimize) {
    case 0:
        return llvm::CodeGenOptLevel::None;
    case 1:
        return llvm::CodeGenOptLevel::Less;
    case 3:
        return llvm::CodeGenOptLevel::Aggressive;
    default:
        return llvm::CodeGenOptLevel::Default;
    }
}

llvm::OptimizationLevel passLevel(int optimize) {
    switch (optimize) {
    case 0:
        return llvm::OptimizationLevel::O0;
    case 1:
        return llvm::OptimizationLevel::O1;
    case 3:
        return llvm::OptimizationLevel::O3;
    default:
        return llvm::OptimizationLevel::O2;
    }
}

std::unique_ptr<llvm::TargetMachine> windowsMachine(const Options& options) {
    initialiseX86();
    const llvm::Triple triple(windowsTriple);
    std::string error;
    const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, error);
    if (!target) {
        throw std::logic_error("LLVM has no x86 target: " + error);
    }
    return std::unique_ptr<llvm::TargetMachine>(
        target->createTargetMachine(triple, processorNames[static_cast<std::size_t>(options.processor)], "",
                                    llvm::TargetOptions(), std::nullopt, std::nullopt, codeGenLevel(options.optimize)));
}

void optimise(llvm::Module& module, llvm::TargetMachine& machine, int optimize) {
    llvm::LoopAnalysisManager loops;
    llvm::FunctionAnalysisManager functions;
    llvm::CGSCCAnalysisManager callGraphs;
    llvm::ModuleAnalysisManager modules;
    llvm::PassBuilder builder(&machine);
    builder.registerModuleAnalyses(modules);
    builder.registerCGSCCAnalyses(callGraphs);
    builder.registerFunctionAnalyses(functions);
    builder.registerLoopAnalyses(loops);
    builder.crossRegisterProxies(loops, functions, callGraphs, modules);
    llvm::ModulePassManager passes = optimize == 0 ? builder.buildO0DefaultPipeline(llvm::OptimizationLevel::O0)
                                                   : builder.buildPerModuleDefaultPipeline(passLevel(optimize));
    passes.run(module, modules);
}

// Every function gets an unwind entry, so a run-time error can walk the stack through it: LLVM writes none for a
// function that can't throw unless asked, and the module's flag asks for the functions LLVM makes itself
// (docs/research/CALL_STACK.md).
void requireUnwindTables(llvm::Module& module) {
    module.setUwtable(llvm::UWTableKind::Async);
    for (llvm::Function& function : module) {
        if (!function.isDeclaration()) {
            function.setUWTableKind(llvm::UWTableKind::Async);
        }
    }
}

diagnostics::Diagnostic cannotWrite(const std::filesystem::path& path, std::string_view why) {
    return {.kind = diagnostics::Kind::cannotWriteFile,
            .span = std::nullopt,
            .message = std::format("can't write `{}`: {}", path.generic_string(), why)};
}

bool writeObject(llvm::Module& module, const Options& options, const std::filesystem::path& path,
                 diagnostics::Collector& collector) {
    std::unique_ptr<llvm::TargetMachine> machine = windowsMachine(options);
    module.setTargetTriple(machine->getTargetTriple());
    module.setDataLayout(machine->createDataLayout());
    std::string problems;
    llvm::raw_string_ostream problemStream(problems);
    if (llvm::verifyModule(module, &problemStream)) {
        throw std::logic_error("lowering made broken LLVM code: " + problems);
    }
    requireUnwindTables(module);
    optimise(module, *machine, options.optimize);

    std::error_code error;
    llvm::raw_fd_ostream file(path.string(), error);
    if (error) {
        collector.report(cannotWrite(path, error.message()));
        return false;
    }
    llvm::legacy::PassManager emit;
    if (machine->addPassesToEmitFile(emit, file, nullptr, llvm::CodeGenFileType::ObjectFile)) {
        throw std::logic_error("LLVM can't write x86 object files");
    }
    emit.run(module);
    return true;
}

// The import libraries the program needs, one per system library, written by LLVM from the names alone: no
// Windows SDK (docs/research/BACKEND_WINDOWS.md).
std::optional<std::vector<std::filesystem::path>> writeImportLibraries(const std::vector<lower::Import>& imports,
                                                                       const std::filesystem::path& workFolder,
                                                                       diagnostics::Collector& collector) {
    std::vector<std::string> libraries;
    for (const lower::Import& import : imports) {
        if (std::ranges::find(libraries, import.library) == libraries.end()) {
            libraries.push_back(import.library);
        }
    }
    std::vector<std::filesystem::path> paths;
    for (const std::string& library : libraries) {
        std::vector<llvm::object::COFFShortExport> exports;
        for (const lower::Import& import : imports) {
            if (import.library == library) {
                llvm::object::COFFShortExport entry;
                entry.Name = import.function;
                exports.push_back(entry);
            }
        }
        const std::filesystem::path path = workFolder / std::filesystem::path(library).replace_extension(".lib");
        if (llvm::Error error = llvm::object::writeImportLibrary(library, path.string(), exports,
                                                                 llvm::COFF::IMAGE_FILE_MACHINE_AMD64, false)) {
            collector.report(cannotWrite(path, llvm::toString(std::move(error))));
            return std::nullopt;
        }
        paths.push_back(path);
    }
    return paths;
}

} // namespace

bool buildExecutable(lower::LoweredProgram& program, const Options& options, const std::filesystem::path& executable,
                     const std::filesystem::path& workFolder, base::StageTimes& times,
                     diagnostics::Collector& collector) {
    const std::filesystem::path object = workFolder / executable.filename().replace_extension(".obj");
    {
        const auto llvmStage = times.time("LLVM");
        if (!writeObject(*program.module, options, object, collector)) {
            return false;
        }
    }
    const auto linking = times.time("linking");
    std::optional<std::vector<std::filesystem::path>> libraries =
        writeImportLibraries(program.imports, workFolder, collector);
    if (!libraries) {
        return false;
    }
    std::vector<std::filesystem::path> inputs = {object};
    inputs.insert(inputs.end(), libraries->begin(), libraries->end());
    return link(inputs, executable, lower::entryName, collector);
}

} // namespace codegen
