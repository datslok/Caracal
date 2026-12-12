#include "lower/runtime.h"

#include "runtime/allocator.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/GlobalVariable.h>

#include <array>
#include <string>

// The program's heap (docs/architecture/allocator.md): one Heap in the program's memory, made at the start by a
// program with lists, taking its pages through ntdll's calls; each block from the checked call or the plain one, as
// the setting says (the user's choice, docs/design/memory.md).

namespace lower {

namespace {

// What a test build's check found, in runtime::HeapProblem's order: each a bug in Caracal, never in the program.
constexpr std::array<const char*, 4> problemTexts = {
    "a block freed with another size than it was made with",
    "a block freed twice",
    "a block freed that it never made",
    "a block written after it was freed",
};

} // namespace

llvm::GlobalVariable* Runtime::heap() {
    if (llvm::GlobalVariable* made = module.getNamedGlobal("caracal.heap")) {
        return made;
    }
    // The runtime's Heap as bytes: the compiler's GCC and the program's clang lay it out alike, both 64-bit Windows.
    llvm::Type* bytes = llvm::ArrayType::get(llvm::Type::getInt8Ty(module.getContext()), sizeof(::runtime::Heap));
    auto* global = new llvm::GlobalVariable(module, bytes, false, llvm::GlobalValue::InternalLinkage,
                                            llvm::ConstantAggregateZero::get(bytes), "caracal.heap");
    global->setAlignment(llvm::Align(alignof(::runtime::Heap)));
    return global;
}

void Runtime::startHeap(llvm::IRBuilder<>& start) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::StructType* callsType = llvm::StructType::get(context, {pointer, pointer});
    auto* calls = new llvm::GlobalVariable(module, callsType, false, llvm::GlobalValue::InternalLinkage,
                                           llvm::ConstantAggregateZero::get(callsType), "caracal.memoryCalls");
    // Filled when the program starts: an imported function's address is read from the import table then.
    windows.storeMemoryCalls(start, calls);

    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    llvm::FunctionType* takeType = llvm::FunctionType::get(pointer, {pointer, i64, i64}, false);
    llvm::FunctionType* giveType =
        llvm::FunctionType::get(llvm::Type::getVoidTy(context), {pointer, pointer, i64}, false);
    llvm::StructType* sourceType = llvm::StructType::get(context, {pointer, pointer, pointer});
    llvm::Constant* source =
        llvm::ConstantStruct::get(sourceType, {machineCodeFunction("caracalWindowsTakePages", takeType),
                                               machineCodeFunction("caracalWindowsGivePages", giveType), calls});
    auto* pages =
        new llvm::GlobalVariable(module, sourceType, true, llvm::GlobalValue::InternalLinkage, source, "caracal.pages");

    llvm::Function* heapStart = machineCodeFunction(
        "caracalHeapStart",
        llvm::FunctionType::get(llvm::Type::getVoidTy(context), {pointer, pointer, pointer, pointer, pointer}, false));
    start.CreateCall(heapStart, {heap(), pages, defineOutOfMemory(), defineHeapBroken(),
                                 llvm::ConstantPointerNull::get(llvm::PointerType::getUnqual(context))});
}

llvm::Value* Runtime::allocate(llvm::IRBuilder<>& builder, llvm::Value* bytes) {
    llvm::Type* pointer = builder.getPtrTy();
    llvm::Function* call =
        machineCodeFunction(checkedHeap ? "caracalAllocateChecked" : "caracalAllocate",
                            llvm::FunctionType::get(pointer, {pointer, builder.getInt64Ty()}, false));
    return builder.CreateCall(call, {heap(), bytes});
}

// caracal.outOfMemory(context, bytes): "… out of memory: 1600000000 bytes needed". The message and the stack of
// docs/design/memory.md come with `reserve` (ROADMAP.md).
llvm::Function* Runtime::defineOutOfMemory() {
    llvm::LLVMContext& context = module.getContext();
    llvm::Function* function =
        errorFunction("caracal.outOfMemory", {llvm::PointerType::getUnqual(context), llvm::Type::getInt64Ty(context)});
    llvm::IRBuilder<> body(&function->getEntryBlock());
    writeText(body, std::string(errorStart) + "out of memory: ");
    body.CreateCall(writeInteger(),
                    {windows.streamNumber(body, Stream::error), function->getArg(1), body.getFalse(), body.getFalse()});
    writeText(body, " bytes needed\n");
    stop(body);
    return function;
}

// caracal.heapBroken(context, problem, block, bytes): a test build's check failed, which ownership leaves to a bug in
// the compiler or the runtime (docs/design/memory.md).
llvm::Function* Runtime::defineHeapBroken() {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    llvm::Function* function = errorFunction(
        "caracal.heapBroken", {pointer, llvm::Type::getInt8Ty(context), pointer, llvm::Type::getInt64Ty(context)});
    llvm::IRBuilder<> body(&function->getEntryBlock());
    llvm::StructType* textType = llvm::StructType::get(context, {pointer, i32});
    std::vector<llvm::Constant*> rows;
    for (const char* problem : problemTexts) {
        const std::string line = std::string(problem) + "\n";
        rows.push_back(llvm::ConstantStruct::get(
            textType, {text(line), llvm::ConstantInt::get(i32, static_cast<std::uint32_t>(line.size()))}));
    }
    llvm::ArrayType* tableType = llvm::ArrayType::get(textType, rows.size());
    auto* table = new llvm::GlobalVariable(module, tableType, true, llvm::GlobalValue::PrivateLinkage,
                                           llvm::ConstantArray::get(tableType, rows), "caracal.heapProblems");
    writeText(body, std::string(errorStart) + "a bug in Caracal, not in your program: the heap found ");
    llvm::Value* row = body.CreateInBoundsGEP(
        tableType, table, {body.getInt64(0), body.CreateZExt(function->getArg(1), body.getInt64Ty())});
    writeText(body, body.CreateLoad(pointer, body.CreateStructGEP(textType, row, 0)),
              body.CreateLoad(i32, body.CreateStructGEP(textType, row, 1)));
    stop(body);
    return function;
}

} // namespace lower
