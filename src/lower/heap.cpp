#include "lower/runtime.h"

#include "runtime/allocator.h"
#include "runtime/leak_report.h"
#include "runtime/lists.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/GlobalVariable.h>

#include <array>
#include <string>

// The program's heap (docs/architecture/allocator.md): one Heap in the program's memory, made at the start by a
// program with lists, taking its pages through ntdll's calls; each block from the checked call or the plain one, as
// the setting says (the user's choice, docs/design/heap.md).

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
    if (checkedHeap && leakStacks) {
        traceStacks(start);
    }
}

// The heap copies Windows' walking calls, so the frame slot they are gathered in may go.
void Runtime::traceStacks(llvm::IRBuilder<>& start) {
    llvm::Type* pointer = start.getPtrTy();
    llvm::Function* trace = machineCodeFunction(
        "caracalHeapTraceStacks",
        llvm::FunctionType::get(start.getVoidTy(), {pointer, pointer, pointer, start.getInt64Ty()}, false));
    const std::vector<llvm::Value*> printing = stackPrinting(start);
    start.CreateCall(trace, {heap(), printing[2], printing[0], printing[1]});
}

llvm::Value* Runtime::allocate(llvm::IRBuilder<>& builder, llvm::Value* bytes, base::Position at,
                               const std::string& madeWhat) {
    llvm::Type* pointer = builder.getPtrTy();
    if (!checkedHeap) {
        llvm::Function* call = machineCodeFunction(
            "caracalAllocate", llvm::FunctionType::get(pointer, {pointer, builder.getInt64Ty()}, false));
        return builder.CreateCall(call, {heap(), bytes});
    }
    llvm::Function* call = machineCodeFunction(
        "caracalAllocateChecked",
        llvm::FunctionType::get(pointer, {pointer, builder.getInt64Ty(), builder.getInt32Ty()}, false));
    return builder.CreateCall(call, {heap(), bytes, builder.getInt32(leakPlace(at, madeWhat))});
}

void Runtime::freeBlock(llvm::IRBuilder<>& builder, llvm::Value* block, llvm::Value* bytes) {
    llvm::Type* pointer = builder.getPtrTy();
    llvm::Function* call = machineCodeFunction(
        checkedHeap ? "caracalFreeChecked" : "caracalFree",
        llvm::FunctionType::get(builder.getVoidTy(), {pointer, pointer, builder.getInt64Ty()}, false));
    builder.CreateCall(call, {heap(), block, bytes});
}

llvm::Value* Runtime::emptyListPointer(llvm::IRBuilder<>& builder, base::Position at, const std::string& madeWhat) {
    if (!checkedHeap) {
        return llvm::ConstantPointerNull::get(builder.getPtrTy());
    }
    return builder.CreateIntToPtr(builder.getInt64(leakPlace(at, madeWhat)), builder.getPtrTy());
}

std::uint32_t Runtime::leakPlace(base::Position at, const std::string& madeWhat) {
    return leakPlaces.try_emplace({at, madeWhat}, static_cast<std::uint32_t>(leakPlaces.size())).first->second;
}

llvm::Constant* Runtime::listNote(const std::string& listType, std::uint64_t elementBytes, std::string_view place) {
    const auto [found, isNew] = listNotes.try_emplace({listType, std::string(place)}, nullptr);
    if (!isNew) {
        return found->second;
    }
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    llvm::Constant* note = llvm::ConstantStruct::getAnon(
        {llvm::ConstantInt::get(llvm::Type::getInt64Ty(context), elementBytes), text(listType),
         llvm::ConstantInt::get(i32, static_cast<std::uint32_t>(listType.size())), text(place),
         llvm::ConstantInt::get(i32, static_cast<std::uint32_t>(place.size()))});
    auto* global = new llvm::GlobalVariable(module, note->getType(), true, llvm::GlobalValue::PrivateLinkage, note,
                                            "caracal.listNote");
    global->setAlignment(llvm::Align(alignof(::runtime::ListNote)));
    found->second = global;
    return global;
}

void Runtime::growList(llvm::IRBuilder<>& builder, llvm::Value* list, llvm::Constant* note) {
    llvm::Type* pointer = builder.getPtrTy();
    llvm::Function* call =
        machineCodeFunction(checkedHeap ? "caracalListGrowChecked" : "caracalListGrow",
                            llvm::FunctionType::get(builder.getVoidTy(), {pointer, pointer, pointer}, false));
    builder.CreateCall(call, {heap(), list, note});
}

void Runtime::reserveList(llvm::IRBuilder<>& builder, llvm::Value* list, llvm::Value* count, llvm::Constant* note) {
    llvm::Type* pointer = builder.getPtrTy();
    llvm::Function* call = machineCodeFunction(
        checkedHeap ? "caracalListReserveChecked" : "caracalListReserve",
        llvm::FunctionType::get(builder.getVoidTy(), {pointer, pointer, builder.getInt64Ty(), pointer}, false));
    builder.CreateCall(call, {heap(), list, count, note});
}

void Runtime::shrinkList(llvm::IRBuilder<>& builder, llvm::Value* list, llvm::Constant* note) {
    llvm::Type* pointer = builder.getPtrTy();
    llvm::Function* call =
        machineCodeFunction(checkedHeap ? "caracalListShrinkChecked" : "caracalListShrink",
                            llvm::FunctionType::get(builder.getVoidTy(), {pointer, pointer, pointer}, false));
    builder.CreateCall(call, {heap(), list, note});
}

void Runtime::copyList(llvm::IRBuilder<>& builder, llvm::Value* list, llvm::Constant* note, base::Position at,
                       const std::string& madeWhat) {
    llvm::Type* pointer = builder.getPtrTy();
    if (!checkedHeap) {
        llvm::Function* call = machineCodeFunction(
            "caracalListCopy", llvm::FunctionType::get(builder.getVoidTy(), {pointer, pointer, pointer}, false));
        builder.CreateCall(call, {heap(), list, note});
        return;
    }
    llvm::Function* call = machineCodeFunction(
        "caracalListCopyChecked",
        llvm::FunctionType::get(builder.getVoidTy(), {pointer, pointer, builder.getInt32Ty(), pointer}, false));
    builder.CreateCall(call, {heap(), list, builder.getInt32(leakPlace(at, madeWhat)), note});
}

llvm::Value* Runtime::endHeap(llvm::IRBuilder<>& end) {
    if (!checkedHeap) {
        return end.getInt32(0);
    }
    llvm::Type* pointer = end.getPtrTy();
    llvm::Function* report = machineCodeFunction(
        "caracalReportLeaks", llvm::FunctionType::get(end.getInt1Ty(), {pointer, pointer, pointer}, false));
    llvm::Value* leaked = end.CreateCall(report, {heap(), defineLeakPlaces(), errorWriter()});
    return end.CreateSelect(leaked, end.getInt32(leakExitCode), end.getInt32(0));
}

// Laid out as src/runtime/leak_report.h says: the count and texts' size, each place's number and text in the map's
// order, then the texts.
llvm::GlobalVariable* Runtime::defineLeakPlaces() {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    std::vector<llvm::Constant*> words;
    std::string texts;
    for (const auto& [key, number] : leakPlaces) {
        const std::string& placeText = key.second;
        words.push_back(llvm::ConstantInt::get(i32, number));
        words.push_back(llvm::ConstantInt::get(i32, static_cast<std::uint32_t>(texts.size())));
        words.push_back(llvm::ConstantInt::get(i32, static_cast<std::uint32_t>(placeText.size())));
        texts += placeText;
    }
    llvm::Constant* header =
        llvm::ConstantStruct::getAnon({llvm::ConstantInt::get(i32, static_cast<std::uint32_t>(leakPlaces.size())),
                                       llvm::ConstantInt::get(i32, static_cast<std::uint32_t>(texts.size()))});
    llvm::Constant* places = llvm::ConstantArray::get(llvm::ArrayType::get(i32, words.size()), words);
    llvm::Constant* textBytes = llvm::ConstantDataArray::getString(context, texts, false);
    llvm::Constant* table = llvm::ConstantStruct::getAnon({header, places, textBytes}, true);
    auto* global = new llvm::GlobalVariable(module, table->getType(), true, llvm::GlobalValue::PrivateLinkage, table,
                                            "caracal.leakPlaces");
    global->setAlignment(llvm::Align(alignof(::runtime::LeakPlaces)));
    return global;
}

// caracal.outOfMemory(context, bytes, list, elements): for a list's block, "… out of memory: a List[f64] needed
// 1.6 GB" and the stack from the list's call (docs/design/heap.md); for any other, "… out of memory: 4096 bytes
// needed".
llvm::Function* Runtime::defineOutOfMemory() {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    llvm::Function* function = errorFunction("caracal.outOfMemory", {pointer, i64, pointer, i64});
    llvm::IRBuilder<> body(&function->getEntryBlock());
    llvm::Value* sizeText = body.CreateAlloca(llvm::ArrayType::get(body.getInt8Ty(), ::runtime::sizeTextBytes));
    writeText(body, std::string(errorStart) + "out of memory: ");
    llvm::Value* note = function->getArg(2);
    auto* forList = llvm::BasicBlock::Create(context, "list", function);
    auto* other = llvm::BasicBlock::Create(context, "other", function);
    body.CreateCondBr(body.CreateIsNull(note), other, forList);

    body.SetInsertPoint(other);
    body.CreateCall(writeInteger(),
                    {windows.streamNumber(body, Stream::error), function->getArg(1), body.getFalse(), body.getFalse()});
    writeText(body, " bytes needed\n");
    stop(body);

    body.SetInsertPoint(forList);
    llvm::StructType* noteType = llvm::StructType::get(context, {i64, pointer, i32, pointer, i32});
    auto field = [&](llvm::Type* type, unsigned index) {
        return body.CreateLoad(type, body.CreateStructGEP(noteType, note, index));
    };
    writeText(body, "a ");
    writeText(body, field(pointer, 1), field(i32, 2));
    writeText(body, " needed ");
    llvm::Value* bytes = body.CreateFMul(body.CreateUIToFP(function->getArg(3), body.getDoubleTy()),
                                         body.CreateUIToFP(field(i64, 0), body.getDoubleTy()));
    llvm::Function* writeSize =
        machineCodeFunction("caracalSizeText", llvm::FunctionType::get(i32, {body.getDoubleTy(), pointer}, false));
    writeText(body, sizeText, body.CreateCall(writeSize, {bytes, sizeText}));
    writeText(body, "\n");
    printStack(body, field(pointer, 3), field(i32, 4));
    stop(body);
    return function;
}

// caracal.heapBroken(context, problem, block, bytes): a test build's check failed, which ownership leaves to a bug in
// the compiler or the runtime (docs/design/heap.md).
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
