#include "lower/lower.h"

#include "lower/body.h"
#include "lower/debug_locations.h"
#include "lower/runtime.h"
#include "lower/types.h"
#include "lower/windows_calls.h"

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/IRBuilder.h>

#include <algorithm>
#include <stdexcept>

namespace lower {

namespace {

// Each function of the program, declared before any body is lowered, so calls may go either way. The script's lines
// are a function too, which the entry calls.
std::vector<llvm::Function*> declareFunctions(const program::Program& program, Types& types, llvm::Module& module) {
    llvm::LLVMContext& context = module.getContext();
    std::vector<llvm::Function*> functions;
    for (std::uint32_t index = 0; index < program.functions.size(); ++index) {
        const program::Function& function = program.functions[program::FunctionId{.value = index}];
        std::vector<llvm::Type*> parameters;
        // A large result is written to a place the caller gives first, as is one given back by where it lies if new.
        const bool givesPlace = program::givesPlace(program, function);
        const bool largeResult = types.isLarge(function.returnType) && !givesPlace;
        if (types.takesResultPlace(program, function)) {
            parameters.push_back(llvm::PointerType::get(context, 0));
        }
        std::vector<unsigned> byAddress;
        for (std::uint32_t parameter = 0; parameter < function.parameterCount; ++parameter) {
            const program::Local& local = function.locals[program::LocalId{.value = parameter}];
            if (types.isByAddress(program, function, parameter)) {
                byAddress.push_back(static_cast<unsigned>(parameters.size()));
                parameters.push_back(llvm::PointerType::get(context, 0));
            } else {
                parameters.push_back(types.of(local.type));
            }
        }
        if (function.toldHolders) {
            parameters.push_back(llvm::PointerType::get(context, 0));
        }
        llvm::Type* returned = givesPlace    ? llvm::PointerType::get(context, 0)
                               : largeResult ? llvm::Type::getVoidTy(context)
                                             : types.of(function.returnType);
        const bool isScript = index == program.script.value;
        functions.push_back(llvm::Function::Create(llvm::FunctionType::get(returned, parameters, false),
                                                   llvm::Function::InternalLinkage,
                                                   isScript ? "caracal.script" : "caracal.function", module));
        // The overlap rule's promise (docs/architecture/no-overlap.md): a wrong one is a wrong program.
        for (const unsigned parameter : byAddress) {
            functions.back()->addParamAttr(parameter, llvm::Attribute::NoAlias);
        }
        if (largeResult) {
            functions.back()->addParamAttr(
                0, llvm::Attribute::getWithStructRetType(context, types.of(function.returnType)));
            functions.back()->addParamAttr(0, llvm::Attribute::NoAlias);
        }
        if (function.fillsDefaults) {
            // Inlined at -O0 too, by LLVM's always-inliner; with no debug data of its own, its code takes the
            // call's place, so the call stack never shows it.
            functions.back()->addFnAttr(llvm::Attribute::AlwaysInline);
        }
    }
    return functions;
}

// Code using decimals makes LLVM name `_fltused`, which the C runtime would define; there is none, so the program
// defines it (docs/research/BACKEND_WINDOWS.md). A styled print counts: the runtime's printer knows decimals too; so
// does a list, whose out-of-memory message works its size out in decimals. A program with lists makes its heap at
// the start; one without carries none of it.
bool usesLists(const program::Program& program) {
    return std::ranges::any_of(program.functions, [](const program::Function& function) {
        return std::ranges::any_of(function.instructions, [](const program::Instruction& instruction) {
            return instruction.op == program::Op::makeList;
        });
    });
}

bool usesDecimals(const program::Program& program) {
    if (!program.printStyles.empty()) {
        return true;
    }
    return std::ranges::any_of(program.functions, [](const program::Function& function) {
        return std::ranges::any_of(
                   function.instructions,
                   [](const program::Instruction& instruction) { return program::isDecimal(instruction.type); }) ||
               std::ranges::any_of(function.locals,
                                   [](const program::Local& local) { return program::isDecimal(local.type); });
    });
}

void defineFloatingPointMarker(llvm::Module& module) {
    llvm::Type* i32 = llvm::Type::getInt32Ty(module.getContext());
    new llvm::GlobalVariable(module, i32, false, llvm::GlobalValue::ExternalLinkage, llvm::ConstantInt::get(i32, 0),
                             "_fltused");
}

} // namespace

LoweredProgram lowerProgram(const program::Program& program, const source::SourceFiles& files,
                            const base::Interner& names, const Options& options, llvm::LLVMContext& context) {
    LoweredProgram lowered = {.module = std::make_unique<llvm::Module>("program", context), .imports = {}};
    llvm::Module& module = *lowered.module;
    // Before any code: a struct's size depends on it.
    module.setTargetTriple(llvm::Triple(windowsTriple));
    module.setDataLayout(module.getTargetTriple().computeDataLayout());
    Types types(program.types, context, module.getDataLayout(), options);
    WindowsCalls windows(module, lowered.imports);
    Runtime runtime(module, windows, options.checkedHeap, options.leakStacks);
    ElementPrinters elementPrinters(program.types, names, types, runtime, module);
    ListFreeing listFreeing(program.types, types, runtime, module, options.freeLists);
    DebugLocations debug(module, files);

    const std::vector<llvm::Function*> functions = declareFunctions(program, types, module);
    const ProgramParts parts = {.program = program,
                                .names = names,
                                .files = files,
                                .functions = functions,
                                .types = types,
                                .runtime = runtime,
                                .elementPrinters = elementPrinters,
                                .listFreeing = listFreeing,
                                .debug = debug,
                                .options = options};
    for (std::uint32_t index = 0; index < program.functions.size(); ++index) {
        BodyLowerer(parts, program::FunctionId{.value = index}).lower();
    }
    debug.finish();
    runtime.mergeLibrary();
    if (usesDecimals(program) || usesLists(program)) {
        defineFloatingPointMarker(module);
    }

    auto* start = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), false),
                                         llvm::Function::ExternalLinkage, entryName, module);
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context, "entry", start));
    runtime.setUpStackOverflow(builder, static_cast<std::uint32_t>(options.stackOverflowRoomKilobytes) * 1024);
    const bool hasHeap = usesLists(program);
    if (hasHeap) {
        runtime.startHeap(builder);
    }
    builder.CreateCall(functions[program.script.value]);
    windows.exitProcess(builder, hasHeap ? runtime.endHeap(builder) : builder.getInt32(0));
    return lowered;
}

} // namespace lower
