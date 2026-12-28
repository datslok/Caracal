#include "lower/windows_calls.h"

#include "lower/frame_slot.h"
#include "runtime/desktop_window.h"

#include <llvm/IR/DerivedTypes.h>

namespace lower {

namespace {

// GetStdHandle's numbers for the streams: STD_OUTPUT_HANDLE, (DWORD)-11, and STD_ERROR_HANDLE, (DWORD)-12.
constexpr std::int32_t standardOutput = -11;
constexpr std::int32_t standardError = -12;

} // namespace

llvm::Function* WindowsCalls::declare(const char* name, llvm::FunctionType* type, const char* library) {
    if (llvm::Function* existing = module.getFunction(name)) {
        return existing;
    }
    // Called through the import table's pointer, as dllimport says; the import library supplies it.
    llvm::Function* function = llvm::Function::Create(type, llvm::Function::ExternalLinkage, name, module);
    function->setDLLStorageClass(llvm::GlobalValue::DLLImportStorageClass);
    imports.push_back({.library = library, .function = name});
    return function;
}

llvm::Value* WindowsCalls::streamNumber(llvm::IRBuilder<>& builder, Stream stream) const {
    return builder.getInt32(stream == Stream::output ? standardOutput : standardError);
}

void WindowsCalls::write(llvm::IRBuilder<>& builder, llvm::Value* stream, llvm::Value* bytes, llvm::Value* length) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* dword = llvm::Type::getInt32Ty(context);
    llvm::Function* getStdHandle = declare("GetStdHandle", llvm::FunctionType::get(pointer, {dword}, false));
    llvm::Function* writeFile =
        declare("WriteFile", llvm::FunctionType::get(dword, {pointer, pointer, dword, pointer, pointer}, false));

    llvm::Value* handle = builder.CreateCall(getStdHandle, {stream});
    llvm::Value* written = frameSlot(builder, dword);
    builder.CreateCall(writeFile, {handle, bytes, length, written,
                                   llvm::ConstantPointerNull::get(llvm::PointerType::getUnqual(context))});
}

llvm::Value* WindowsCalls::stackWalking(llvm::IRBuilder<>& builder) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    llvm::Function* captureContext =
        declare("RtlCaptureContext", llvm::FunctionType::get(llvm::Type::getVoidTy(context), {pointer}, false));
    llvm::Function* lookupFunctionEntry =
        declare("RtlLookupFunctionEntry", llvm::FunctionType::get(pointer, {i64, pointer, pointer}, false));
    llvm::Function* virtualUnwind =
        declare("RtlVirtualUnwind",
                llvm::FunctionType::get(pointer, {i32, i64, i64, pointer, pointer, pointer, pointer, pointer}, false));
    llvm::StructType* walking = llvm::StructType::get(context, {pointer, pointer, pointer});
    llvm::Value* slot = frameSlot(builder, walking);
    builder.CreateStore(captureContext, builder.CreateStructGEP(walking, slot, 0));
    builder.CreateStore(lookupFunctionEntry, builder.CreateStructGEP(walking, slot, 1));
    builder.CreateStore(virtualUnwind, builder.CreateStructGEP(walking, slot, 2));
    return slot;
}

void WindowsCalls::storeMemoryCalls(llvm::IRBuilder<>& builder, llvm::Value* place) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    llvm::Function* allocate =
        declare("NtAllocateVirtualMemory",
                llvm::FunctionType::get(i32, {pointer, pointer, i64, pointer, i32, i32}, false), "ntdll.dll");
    llvm::Function* free = declare("NtFreeVirtualMemory",
                                   llvm::FunctionType::get(i32, {pointer, pointer, pointer, i32}, false), "ntdll.dll");
    llvm::StructType* calls = llvm::StructType::get(context, {pointer, pointer});
    builder.CreateStore(allocate, builder.CreateStructGEP(calls, place, 0));
    builder.CreateStore(free, builder.CreateStructGEP(calls, place, 1));
}

void WindowsCalls::storeDesktopCalls(llvm::IRBuilder<>& builder, llvm::Value* place) {
    // Only their addresses are taken, so their own types are the runtime's to know.
    llvm::FunctionType* anyType = llvm::FunctionType::get(builder.getVoidTy(), false);
    std::uint64_t index = 0;
    for (const ::runtime::DesktopCallName& call : ::runtime::desktopCallNames) {
        llvm::Function* function = declare(call.function, anyType, call.library);
        builder.CreateStore(function, builder.CreateConstGEP1_64(builder.getPtrTy(), place, index));
        ++index;
    }
}

void WindowsCalls::keepStackForOverflow(llvm::IRBuilder<>& builder, std::uint32_t bytes) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* dword = llvm::Type::getInt32Ty(context);
    llvm::Function* guarantee = declare("SetThreadStackGuarantee",
                                        llvm::FunctionType::get(dword, {llvm::PointerType::getUnqual(context)}, false));
    llvm::Value* size = frameSlot(builder, dword);
    builder.CreateStore(builder.getInt32(bytes), size);
    builder.CreateCall(guarantee, {size});
}

void WindowsCalls::addExceptionHandler(llvm::IRBuilder<>& builder, llvm::Function* handler) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* ulong = llvm::Type::getInt32Ty(context);
    llvm::Function* add =
        declare("AddVectoredExceptionHandler", llvm::FunctionType::get(pointer, {ulong, pointer}, false));
    // First: 1 puts it before any other handler.
    builder.CreateCall(add, {builder.getInt32(1), handler});
}

llvm::Value* WindowsCalls::stackBytes(llvm::IRBuilder<>& builder) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    llvm::Function* limits =
        declare("GetCurrentThreadStackLimits",
                llvm::FunctionType::get(llvm::Type::getVoidTy(context), {pointer, pointer}, false));
    llvm::Value* low = frameSlot(builder, i64);
    llvm::Value* high = frameSlot(builder, i64);
    builder.CreateCall(limits, {low, high});
    return builder.CreateSub(builder.CreateLoad(i64, high), builder.CreateLoad(i64, low));
}

void WindowsCalls::exitProcess(llvm::IRBuilder<>& builder, llvm::Value* code) {
    llvm::LLVMContext& context = module.getContext();
    llvm::Function* exit = declare("ExitProcess", llvm::FunctionType::get(llvm::Type::getVoidTy(context),
                                                                          {llvm::Type::getInt32Ty(context)}, false));
    exit->setDoesNotReturn();
    builder.CreateCall(exit, {code});
    builder.CreateUnreachable();
}

} // namespace lower
