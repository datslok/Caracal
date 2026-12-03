#include "codegen/codegen.h"

#include "codegen/link.h"
#include "codegen/stack_table.h"

#include <llvm-c/Target.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/IR/Verifier.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Object/COFFImportFile.h>
#include <llvm/Object/ObjectFile.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Support/MemoryBuffer.h>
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

// LLVM's optimiser, then the functions made visible to the stack table's object.
void prepare(llvm::Module& module, llvm::TargetMachine& machine, int optimize) {
    module.setTargetTriple(machine.getTargetTriple());
    module.setDataLayout(machine.createDataLayout());
    std::string problems;
    llvm::raw_string_ostream problemStream(problems);
    if (llvm::verifyModule(module, &problemStream)) {
        throw std::logic_error("lowering made broken LLVM code: " + problems);
    }
    requireUnwindTables(module);
    optimise(module, machine, optimize);
    exposeFunctionsToTheStackTable(module);
}

// The module's object file, in memory: written out for lld and read back for the stack table.
llvm::SmallVector<char, 0> emitObject(llvm::Module& module, llvm::TargetMachine& machine) {
    llvm::SmallVector<char, 0> bytes;
    llvm::raw_svector_ostream stream(bytes);
    llvm::legacy::PassManager emit;
    if (machine.addPassesToEmitFile(emit, stream, nullptr, llvm::CodeGenFileType::ObjectFile)) {
        throw std::logic_error("LLVM can't write x86 object files");
    }
    emit.run(module);
    return bytes;
}

bool writeFile(const std::filesystem::path& path, llvm::ArrayRef<char> bytes, diagnostics::Collector& collector) {
    std::error_code error;
    llvm::raw_fd_ostream file(path.string(), error);
    if (error) {
        collector.report(cannotWrite(path, error.message()));
        return false;
    }
    file.write(bytes.data(), bytes.size());
    return true;
}

// The call-stack table, from the program's object, as an object of its own (codegen/stack_table.h).
llvm::SmallVector<char, 0> emitStackTable(llvm::ArrayRef<char> programObject, llvm::LLVMContext& context,
                                          llvm::TargetMachine& machine) {
    const llvm::MemoryBufferRef buffer(llvm::StringRef(programObject.data(), programObject.size()), "program");
    std::unique_ptr<llvm::object::ObjectFile> object =
        llvm::cantFail(llvm::object::ObjectFile::createObjectFile(buffer));
    std::unique_ptr<llvm::Module> table = stackTableModule(*object, context);
    table->setTargetTriple(machine.getTargetTriple());
    table->setDataLayout(machine.createDataLayout());
    return emitObject(*table, machine);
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
                     const std::filesystem::path& workFolder, const std::vector<std::filesystem::path>& libraries,
                     base::StageTimes& times, diagnostics::Collector& collector) {
    const std::filesystem::path object = workFolder / executable.filename().replace_extension(".obj");
    const std::filesystem::path tableObject = workFolder / "stack_table.obj";
    std::unique_ptr<llvm::TargetMachine> machine = windowsMachine(options);
    llvm::SmallVector<char, 0> objectBytes;
    {
        const auto llvmStage = times.time("LLVM");
        prepare(*program.module, *machine, options.optimize);
        objectBytes = emitObject(*program.module, *machine);
        if (!writeFile(object, objectBytes, collector)) {
            return false;
        }
    }
    {
        const auto tableStage = times.time("stack table");
        if (!writeFile(tableObject, emitStackTable(objectBytes, program.module->getContext(), *machine), collector)) {
            return false;
        }
    }
    const auto linking = times.time("linking");
    std::optional<std::vector<std::filesystem::path>> importLibraries =
        writeImportLibraries(program.imports, workFolder, collector);
    if (!importLibraries) {
        return false;
    }
    std::vector<std::filesystem::path> inputs = {object, tableObject};
    inputs.insert(inputs.end(), libraries.begin(), libraries.end());
    inputs.insert(inputs.end(), importLibraries->begin(), importLibraries->end());
    return link({.inputs = inputs,
                 .executable = executable,
                 .entry = lower::entryName,
                 .stackMegabytes = options.stackMegabytes},
                collector);
}

} // namespace codegen
