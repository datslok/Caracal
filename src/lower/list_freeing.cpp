#include "lower/list_freeing.h"

namespace lower {

using program::Type;

// A list without room has no block, as one never given anything or moved away.
void ListFreeing::freeList(llvm::IRBuilder<>& builder, llvm::Value* list, Type type) {
    if (!frees) {
        return;
    }
    freeInside(builder, list, type);
    llvm::Function* function = builder.GetInsertBlock()->getParent();
    llvm::Value* room = builder.CreateExtractValue(list, 2);
    auto* free = llvm::BasicBlock::Create(module.getContext(), "free", function);
    auto* freed = llvm::BasicBlock::Create(module.getContext(), "freed", function);
    builder.CreateCondBr(builder.CreateICmpEQ(room, builder.getInt64(0)), freed, free);
    builder.SetInsertPoint(free);
    const std::uint64_t elementBytes = types.bytes(table.shape(type).element);
    runtime.freeBlock(builder, builder.CreateExtractValue(list, 0),
                      builder.CreateNUWMul(room, builder.getInt64(elementBytes)));
    builder.CreateBr(freed);
    builder.SetInsertPoint(freed);
}

void ListFreeing::freeInside(llvm::IRBuilder<>& builder, llvm::Value* list, Type type) {
    if (!frees || !table.isList(table.shape(type).element)) {
        return;
    }
    const auto found = functions.find(type);
    llvm::Function* function = found != functions.end() ? found->second : made(type);
    functions.emplace(type, function);
    builder.CreateCall(function, {builder.CreateExtractValue(list, 0), builder.CreateExtractValue(list, 1)});
}

// caracal.freeInside(elements, length): frees each of the lists lying at `elements`.
llvm::Function* ListFreeing::made(Type type) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    auto* function =
        llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), {pointer, i64}, false),
                               llvm::Function::InternalLinkage, "caracal.freeInside", module);
    auto* entry = llvm::BasicBlock::Create(context, "entry", function);
    auto* header = llvm::BasicBlock::Create(context, "each", function);
    auto* body = llvm::BasicBlock::Create(context, "body", function);
    auto* end = llvm::BasicBlock::Create(context, "end", function);
    llvm::IRBuilder<> builder(entry);
    builder.CreateBr(header);
    builder.SetInsertPoint(header);
    llvm::PHINode* position = builder.CreatePHI(i64, 2);
    position->addIncoming(builder.getInt64(0), entry);
    builder.CreateCondBr(builder.CreateICmpULT(position, function->getArg(1)), body, end);
    builder.SetInsertPoint(body);
    const Type inner = table.shape(type).element;
    llvm::Type* parts = types.of(inner);
    freeList(builder, builder.CreateLoad(parts, builder.CreateInBoundsGEP(parts, function->getArg(0), position)),
             inner);
    position->addIncoming(builder.CreateNUWAdd(position, builder.getInt64(1)), builder.GetInsertBlock());
    builder.CreateBr(header);
    builder.SetInsertPoint(end);
    builder.CreateRetVoid();
    return function;
}

} // namespace lower
