#include "lower/runtime.h"

#include "lower/frame_slot.h"

#include "runtime/bitcode.h"
#include "runtime/runtime.h"
#include "runtime/stack_table.h"

#include <llvm/Bitcode/BitcodeReader.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DebugInfo.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/Linker/Linker.h>

#include <stdexcept>
#include <string>

namespace lower {

namespace {

// A u64 needs at most 20 digits, an i64 19 and a minus sign, and the line's end.
constexpr std::uint64_t integerBufferBytes = 24;

// The end of an overflow's message: " doesn't fit in u8" and the line's end.
std::string doesNotFit(program::Type type) {
    return " doesn't fit in " + std::string(program::nameOf(type)) + "\n";
}

// Windows' EXCEPTION_STACK_OVERFLOW, and what a vectored handler returns to pass an exception on.
constexpr std::uint32_t stackOverflowCode = 0xC00000FD;
constexpr std::int32_t continueSearch = 0;
constexpr std::uint64_t bytesPerMegabyte = 1024 * 1024;

} // namespace

llvm::Function* Runtime::writeInteger() {
    if (!integerWriter) {
        integerWriter = defineWriteInteger();
    }
    return integerWriter;
}

/*
 * caracal.writeInteger(stream, number, lineEnd, isSigned): digits written from the buffer's end backwards, the
 * remainder by 10 each time, then a minus sign if negative, then one write. The magnitude is divided unsigned, so the
 * most negative i64, whose negation doesn't fit, still prints, and so does a u64, read as never negative. The line's
 * end, when asked for, is the buffer's last byte; without it the digits take that byte.
 */
llvm::Function* Runtime::defineWriteInteger() {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* i64 = llvm::Type::getInt64Ty(context);
    llvm::Type* i8 = llvm::Type::getInt8Ty(context);
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    auto* function = llvm::Function::Create(
        llvm::FunctionType::get(llvm::Type::getVoidTy(context),
                                {i32, i64, llvm::Type::getInt1Ty(context), llvm::Type::getInt1Ty(context)}, false),
        llvm::Function::InternalLinkage, "caracal.writeInteger", module);
    llvm::Value* stream = function->getArg(0);
    llvm::Value* number = function->getArg(1);
    llvm::Value* lineEnd = function->getArg(2);
    auto* entry = llvm::BasicBlock::Create(context, "entry", function);
    auto* digits = llvm::BasicBlock::Create(context, "digits", function);
    auto* afterDigits = llvm::BasicBlock::Create(context, "afterDigits", function);
    auto* sign = llvm::BasicBlock::Create(context, "sign", function);
    auto* write = llvm::BasicBlock::Create(context, "write", function);
    llvm::IRBuilder<> builder(entry);

    llvm::Value* buffer = builder.CreateAlloca(llvm::ArrayType::get(i8, integerBufferBytes));
    auto byteAt = [&](llvm::Value* index) { return builder.CreateGEP(i8, buffer, index); };
    llvm::Value* isNegative =
        builder.CreateAnd(function->getArg(3), builder.CreateICmpSLT(number, builder.getInt64(0)));
    llvm::Value* magnitude = builder.CreateSelect(isNegative, builder.CreateNeg(number), number);
    llvm::Value* last = builder.getInt64(integerBufferBytes - 1);
    builder.CreateStore(builder.getInt8('\n'), byteAt(last));
    llvm::Value* digitsEnd = builder.CreateSelect(lineEnd, last, builder.getInt64(integerBufferBytes));
    builder.CreateBr(digits);

    builder.SetInsertPoint(digits);
    llvm::PHINode* position = builder.CreatePHI(i64, 2);
    llvm::PHINode* rest = builder.CreatePHI(i64, 2);
    llvm::Value* digitPosition = builder.CreateSub(position, builder.getInt64(1));
    llvm::Value* digit = builder.CreateTrunc(builder.CreateURem(rest, builder.getInt64(10)), i8);
    builder.CreateStore(builder.CreateAdd(digit, builder.getInt8('0')), byteAt(digitPosition));
    llvm::Value* nextRest = builder.CreateUDiv(rest, builder.getInt64(10));
    builder.CreateCondBr(builder.CreateICmpEQ(nextRest, builder.getInt64(0)), afterDigits, digits);
    position->addIncoming(digitsEnd, entry);
    position->addIncoming(digitPosition, digits);
    rest->addIncoming(magnitude, entry);
    rest->addIncoming(nextRest, digits);

    builder.SetInsertPoint(afterDigits);
    builder.CreateCondBr(isNegative, sign, write);

    builder.SetInsertPoint(sign);
    llvm::Value* signPosition = builder.CreateSub(digitPosition, builder.getInt64(1));
    builder.CreateStore(builder.getInt8('-'), byteAt(signPosition));
    builder.CreateBr(write);

    builder.SetInsertPoint(write);
    llvm::PHINode* start = builder.CreatePHI(i64, 2);
    start->addIncoming(digitPosition, afterDigits);
    start->addIncoming(signPosition, sign);
    llvm::Value* length = builder.CreateTrunc(builder.CreateSub(builder.getInt64(integerBufferBytes), start), i32);
    windows.write(builder, stream, byteAt(start), length);
    builder.CreateRetVoid();
    return function;
}

/*
 * caracal.writeDecimal(stream, number, lineEnd), and caracal.writeF32: the runtime's C++ lays the text out in a
 * buffer (caracalFormatDecimal, caracalFormatF32), the line's end goes after it, then one write, which takes the line's
 * end only if asked. A function of its own, so its buffer is set aside once, at its start, however many times a loop
 * prints.
 */
llvm::Function* Runtime::writeDecimal(program::Type type) {
    const bool isF32 = type == program::Type::f32;
    llvm::Function*& writer = isF32 ? f32Writer : decimalWriter;
    if (writer) {
        return writer;
    }
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    llvm::Type* number = isF32 ? llvm::Type::getFloatTy(context) : llvm::Type::getDoubleTy(context);
    llvm::Type* i8 = llvm::Type::getInt8Ty(context);
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    writer = llvm::Function::Create(
        llvm::FunctionType::get(llvm::Type::getVoidTy(context), {i32, number, llvm::Type::getInt1Ty(context)}, false),
        llvm::Function::InternalLinkage, isF32 ? "caracal.writeF32" : "caracal.writeDecimal", module);
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context, "entry", writer));
    // One byte more than the longest text, for the line's end.
    llvm::Value* buffer = builder.CreateAlloca(llvm::ArrayType::get(i8, ::runtime::decimalTextBytes + 1));
    llvm::Function* format = machineCodeFunction(isF32 ? "caracalFormatF32" : "caracalFormatDecimal",
                                                 llvm::FunctionType::get(i32, {number, pointer}, false));
    llvm::Value* length = builder.CreateCall(format, {writer->getArg(1), buffer});
    builder.CreateStore(builder.getInt8('\n'), builder.CreateGEP(i8, buffer, length));
    llvm::Value* lineEndBytes = builder.CreateZExt(writer->getArg(2), i32);
    windows.write(builder, writer->getArg(0), buffer, builder.CreateAdd(length, lineEndBytes));
    builder.CreateRetVoid();
    return writer;
}

void Runtime::printDecimal(llvm::IRBuilder<>& builder, llvm::Value* number, program::Type type, bool lineEnd) {
    builder.CreateCall(writeDecimal(type),
                       {windows.streamNumber(builder, Stream::output), number, builder.getInt1(lineEnd)});
}

// A function of its own for its buffer, as caracal.writeDecimal is: the stream, then what the runtime's takes.
llvm::Function* Runtime::cellWriter(const std::string& kind, llvm::ArrayRef<llvm::Type*> parameters) {
    llvm::Function*& writer = cellWriters[kind];
    if (writer) {
        return writer;
    }
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    std::vector<llvm::Type*> writerParameters = {i32};
    writerParameters.insert(writerParameters.end(), parameters.begin(), parameters.end());
    std::vector<llvm::Type*> formatParameters = parameters.vec();
    formatParameters.push_back(llvm::PointerType::getUnqual(context));
    writer = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), writerParameters, false),
                                    llvm::Function::InternalLinkage, "caracal.write" + kind, module);
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context, "entry", writer));
    llvm::Value* buffer = builder.CreateAlloca(llvm::ArrayType::get(builder.getInt8Ty(), ::runtime::cellTextBytes));
    std::vector<llvm::Value*> arguments;
    for (llvm::Argument& argument : llvm::drop_begin(writer->args())) {
        arguments.push_back(&argument);
    }
    arguments.push_back(buffer);
    const std::string name = "caracal" + kind;
    llvm::Function* format = machineCodeFunction(name.c_str(), llvm::FunctionType::get(i32, formatParameters, false));
    windows.write(builder, writer->getArg(0), buffer, builder.CreateCall(format, arguments));
    builder.CreateRetVoid();
    return writer;
}

namespace {

/*
 * Which of the runtime's printing functions takes a value: whole numbers by their sign, decimals by their type, any
 * decimal with `decimals` given as fixed digits; a whole number takes no `decimals`.
 */
std::string printedKind(program::Type type, bool hasDecimals) {
    if (type == program::Type::boolean) {
        return "Bool";
    }
    if (program::isDecimal(type)) {
        return hasDecimals ? "Fixed" : (type == program::Type::f32 ? "F32" : "Decimal");
    }
    return program::isUnsigned(type) ? "Unsigned" : "Signed";
}

} // namespace

void Runtime::printCell(llvm::IRBuilder<>& builder, llvm::Value* value, program::Type type, llvm::Value* decimals,
                        llvm::Value* width, char ending) {
    const std::string kind = printedKind(type, decimals != nullptr);
    std::vector<llvm::Value*> arguments = {windows.streamNumber(builder, Stream::output)};
    if (type == program::Type::boolean) {
        // As Windows' conventions pass a C++ bool: a byte, 0 or 1.
        value = builder.CreateZExt(value, builder.getInt8Ty());
    } else if (kind == "Fixed") {
        value = builder.CreateFPExt(value, builder.getDoubleTy());
    }
    arguments.push_back(value);
    if (kind == "Fixed") {
        arguments.push_back(builder.CreateTrunc(decimals, builder.getInt32Ty()));
    }
    arguments.push_back(width ? builder.CreateTrunc(width, builder.getInt32Ty()) : builder.getInt32(0));
    arguments.push_back(builder.getInt32(static_cast<std::uint32_t>(ending)));
    std::vector<llvm::Type*> parameters;
    for (const llvm::Value* argument : llvm::drop_begin(arguments)) {
        parameters.push_back(argument->getType());
    }
    builder.CreateCall(cellWriter(kind + "Cell", parameters), arguments);
}

void Runtime::printList(llvm::IRBuilder<>& builder, const PrintedList& list, program::Type elementType) {
    const std::string kind = printedKind(elementType, list.decimals != nullptr);
    std::vector<llvm::Value*> arguments = {list.elements, list.length};
    if (kind == "Fixed" || program::isWhole(elementType)) {
        arguments.push_back(builder.getInt64(list.elementBytes));
    }
    if (kind == "Fixed") {
        arguments.push_back(builder.CreateTrunc(list.decimals, builder.getInt32Ty()));
    }
    // As Windows' conventions pass a C++ bool: a byte, 0 or 1.
    arguments.push_back(list.all ? builder.CreateZExt(list.all, builder.getInt8Ty()) : builder.getInt8(0));
    arguments.push_back(builder.getInt32(static_cast<std::uint32_t>(list.ending)));
    arguments.push_back(outputWriter());
    callMachineCode(builder, "caracalPrintList" + kind, arguments);
}

void Runtime::printRows(llvm::IRBuilder<>& builder, const PrintedList& list, llvm::Function* gatherElement) {
    callMachineCode(builder, "caracalPrintRows",
                    {list.elements, list.length, builder.getInt64(list.elementBytes), gatherElement,
                     list.decimals ? builder.CreateTrunc(list.decimals, builder.getInt32Ty()) : builder.getInt32(0),
                     list.all ? builder.CreateZExt(list.all, builder.getInt8Ty()) : builder.getInt8(0),
                     builder.getInt32(static_cast<std::uint32_t>(list.ending)), outputWriter()});
}

void Runtime::printGathered(llvm::IRBuilder<>& builder, llvm::Value* address, llvm::Function* gather,
                            const PrintedWhole& printed) {
    callMachineCode(
        builder, "caracalPrintGathered",
        {address, gather,
         printed.decimals ? builder.CreateTrunc(printed.decimals, builder.getInt32Ty()) : builder.getInt32(0),
         printed.all ? builder.CreateZExt(printed.all, builder.getInt8Ty()) : builder.getInt8(0),
         builder.getInt32(static_cast<std::uint32_t>(printed.ending)), outputWriter()});
}

void Runtime::printAligned(llvm::IRBuilder<>& builder, const PrintedList& list, llvm::Value* aligned,
                           llvm::Function* gatherRow) {
    callMachineCode(builder, "caracalPrintAligned",
                    {list.elements, list.length, gatherRow,
                     list.decimals ? builder.CreateTrunc(list.decimals, builder.getInt32Ty()) : builder.getInt32(0),
                     list.all ? builder.CreateZExt(list.all, builder.getInt8Ty()) : builder.getInt8(0),
                     builder.CreateZExt(aligned, builder.getInt8Ty()),
                     builder.getInt32(static_cast<std::uint32_t>(list.ending)), outputWriter(), heap()});
}

void Runtime::gatherList(llvm::IRBuilder<>& builder, llvm::Value* gathered, const PrintedList& list,
                         llvm::Function* gatherElement) {
    callMachineCode(
        builder, "caracalGatherList",
        {gathered, list.elements, list.length, builder.getInt64(list.elementBytes), gatherElement, list.decimals});
}

void Runtime::gatherText(llvm::IRBuilder<>& builder, llvm::Value* gathered, std::string_view bytes) {
    callMachineCode(builder, "caracalGatherText",
                    {gathered, text(bytes), builder.getInt32(static_cast<std::uint32_t>(bytes.size()))});
}

void Runtime::gatherValue(llvm::IRBuilder<>& builder, llvm::Value* gathered, llvm::Value* value, program::Type type,
                          llvm::Value* decimals) {
    const std::string kind = printedKind(type, decimals != nullptr);
    if (kind == "Fixed") {
        callMachineCode(builder, "caracalGatherFixed",
                        {gathered, builder.CreateFPExt(value, builder.getDoubleTy()), decimals});
        return;
    }
    callMachineCode(builder, "caracalGather" + kind, {gathered, value});
}

void Runtime::printInteger(llvm::IRBuilder<>& builder, llvm::Value* number, bool isSigned, bool lineEnd) {
    builder.CreateCall(writeInteger(), {windows.streamNumber(builder, Stream::output), number, builder.getInt1(lineEnd),
                                        builder.getInt1(isSigned)});
}

void Runtime::printText(llvm::IRBuilder<>& builder, std::string_view bytes) {
    windows.write(builder, windows.streamNumber(builder, Stream::output), text(bytes),
                  builder.getInt32(static_cast<std::uint32_t>(bytes.size())));
}

// One write of either text, picked by the value: no branch, no helper function.
void Runtime::printBool(llvm::IRBuilder<>& builder, llvm::Value* value, bool lineEnd) {
    const std::string_view ending = lineEnd ? "\n" : "";
    const std::string yes = std::string("true") + std::string(ending);
    const std::string no = std::string("false") + std::string(ending);
    llvm::Value* bytes = builder.CreateSelect(value, text(yes), text(no));
    llvm::Value* length = builder.CreateSelect(value, builder.getInt32(static_cast<std::uint32_t>(yes.size())),
                                               builder.getInt32(static_cast<std::uint32_t>(no.size())));
    windows.write(builder, windows.streamNumber(builder, Stream::output), bytes, length);
}

llvm::Function* Runtime::libraryFunction(const char* name, llvm::FunctionType* type) {
    usesLibrary = true;
    return llvm::cast<llvm::Function>(module.getOrInsertFunction(name, type).getCallee());
}

// The same numbers in always give the same number out and nothing else is touched, which LLVM can't see in machine
// code: told so, it still works `cos(angle)` out once before a loop, not every round (16 times as fast, measured).
llvm::Function* Runtime::pureFunction(const std::string& name, llvm::FunctionType* type) {
    llvm::Function* function = libraryFunction(name.c_str(), type);
    function->setDoesNotAccessMemory();
    function->setDoesNotThrow();
    function->setWillReturn();
    return function;
}

// The library's f64 or f32 form, by the values' own type.
llvm::Value* Runtime::decimalCall(llvm::IRBuilder<>& builder, const char* name, llvm::Value* left, llvm::Value* right) {
    llvm::Type* type = left->getType();
    const std::string fullName = std::string(name) + (type->isFloatTy() ? "F32" : "");
    return builder.CreateCall(pureFunction(fullName, llvm::FunctionType::get(type, {type, type}, false)),
                              {left, right});
}

llvm::Value* Runtime::decimalCall(llvm::IRBuilder<>& builder, const char* name, llvm::Value* number) {
    llvm::Type* type = number->getType();
    const std::string fullName = std::string(name) + (type->isFloatTy() ? "F32" : "");
    return builder.CreateCall(pureFunction(fullName, llvm::FunctionType::get(type, {type}, false)), {number});
}

llvm::Value* Runtime::wholeExponentCall(llvm::IRBuilder<>& builder, const char* name, llvm::Value* number,
                                        llvm::Value* exponent) {
    llvm::Type* type = number->getType();
    const std::string fullName = std::string(name) + (type->isFloatTy() ? "F32" : "");
    llvm::FunctionType* signature = llvm::FunctionType::get(type, {type, builder.getInt64Ty()}, false);
    return builder.CreateCall(pureFunction(fullName, signature), {number, exponent});
}

llvm::Value* Runtime::sine(llvm::IRBuilder<>& builder, llvm::Value* number) {
    return decimalCall(builder, "caracalSine", number);
}

llvm::Value* Runtime::cosine(llvm::IRBuilder<>& builder, llvm::Value* number) {
    return decimalCall(builder, "caracalCosine", number);
}

llvm::Value* Runtime::floorDivideDecimal(llvm::IRBuilder<>& builder, llvm::Value* left, llvm::Value* right) {
    return decimalCall(builder, "caracalFloorDivide", left, right);
}

llvm::Value* Runtime::remainderDecimal(llvm::IRBuilder<>& builder, llvm::Value* left, llvm::Value* right) {
    return decimalCall(builder, "caracalRemainder", left, right);
}

llvm::Value* Runtime::decimalPower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent) {
    return decimalCall(builder, "caracalPower", number, exponent);
}

llvm::Value* Runtime::wholeExponentPower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent,
                                         bool unsignedExponent) {
    return wholeExponentCall(builder, unsignedExponent ? "caracalPowerUnsigned" : "caracalPowerWhole", number,
                             exponent);
}

llvm::Value* Runtime::fastPower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent,
                                bool unsignedExponent) {
    return wholeExponentCall(builder, unsignedExponent ? "caracalFastPowerUnsigned" : "caracalFastPowerWhole", number,
                             exponent);
}

llvm::Value* Runtime::compareWholeDecimal(llvm::IRBuilder<>& builder, llvm::Value* whole, llvm::Value* decimal,
                                          bool isUnsigned) {
    const char* name = isUnsigned ? "caracalCompareUnsignedDecimal" : "caracalCompareWholeDecimal";
    llvm::FunctionType* type =
        llvm::FunctionType::get(builder.getInt32Ty(), {builder.getInt64Ty(), builder.getDoubleTy()}, false);
    return builder.CreateCall(libraryFunction(name, type), {whole, decimal});
}

llvm::Value* Runtime::compareNumbers(llvm::IRBuilder<>& builder, program::Op op, program::Type element,
                                     llvm::Value* left, llvm::Value* right, llvm::Value* count) {
    const bool isSame = op == program::Op::sameNumbers;
    const std::string question = isSame ? "Same" : op == program::Op::lessNumbers ? "Less" : "LessEqual";
    // Equal bits are equal whole numbers whatever their sign, so one function a size does for both.
    const std::string kind = program::isDecimal(element)               ? "F"
                             : !isSame && program::isUnsigned(element) ? "Unsigned"
                                                                       : "Whole";
    const unsigned bits = element == program::Type::boolean ? 8 : program::bitsOf(element);
    const std::string name = "caracal" + question + kind + std::to_string(bits);
    llvm::FunctionType* type = llvm::FunctionType::get(
        builder.getInt1Ty(), {builder.getPtrTy(), builder.getPtrTy(), builder.getInt64Ty()}, false);
    llvm::CallInst* call = builder.CreateCall(libraryFunction(name.c_str(), type), {left, right, count});
    // Its short part in place: a call would cost a short list more than comparing it (measured).
    call->addFnAttr(llvm::Attribute::AlwaysInline);
    return call;
}

/*
 * The bitcode clang made when Caracal was built (src/runtime/CMakeLists.txt), read back and linked in, only what the
 * program calls. Its functions become internal, so LLVM may inline them and drops what goes unused, and lose clang's
 * processor level, so the program's own setting applies (docs/architecture/runtime.md).
 */
void Runtime::mergeLibrary() {
    if (!usesLibrary) {
        return;
    }
    const std::span<const unsigned char> bytes = ::runtime::bitcode();
    const llvm::MemoryBufferRef buffer(llvm::StringRef(reinterpret_cast<const char*>(bytes.data()), bytes.size()),
                                       "runtime");
    // Lazily: a function's body is read only if the linker takes it, so the cost grows with what the program calls,
    // not with the runtime's size (measured: sine's 44 KB cost every decimal program 1.7 ms when read whole).
    llvm::Expected<std::unique_ptr<llvm::Module>> library = llvm::getLazyBitcodeModule(buffer, module.getContext());
    if (!library) {
        throw std::logic_error("the runtime's bitcode doesn't read: " + llvm::toString(library.takeError()));
    }
    (*library)->setTargetTriple(module.getTargetTriple());
    (*library)->setDataLayout(module.getDataLayout());
    std::vector<std::string> defined;
    for (const llvm::GlobalValue& global : (*library)->global_values()) {
        if (!global.isDeclaration()) {
            defined.push_back(global.getName().str());
        }
    }
    if (llvm::Linker::linkModules(module, std::move(*library), llvm::Linker::LinkOnlyNeeded)) {
        throw std::logic_error("the runtime's bitcode doesn't link");
    }
    for (const std::string& name : defined) {
        llvm::GlobalValue* global = module.getNamedValue(name);
        if (!global || global->isDeclaration()) {
            continue;
        }
        global->setLinkage(llvm::GlobalValue::InternalLinkage);
        if (auto* function = llvm::dyn_cast<llvm::Function>(global)) {
            // Its body, read only now, keeps none of the runtime's debug information.
            llvm::stripDebugInfo(*function);
            function->removeFnAttr("target-cpu");
            function->removeFnAttr("target-features");
            function->removeFnAttr("tune-cpu");
        }
    }
}

llvm::Constant* Runtime::text(std::string_view bytes) {
    auto found = texts.find(bytes);
    if (found != texts.end()) {
        return found->second;
    }
    llvm::Constant* data = llvm::ConstantDataArray::getString(module.getContext(), bytes, false);
    auto* global = new llvm::GlobalVariable(module, data->getType(), true, llvm::GlobalValue::PrivateLinkage, data);
    global->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);
    texts.emplace(std::string(bytes), global);
    return global;
}

void Runtime::writeText(llvm::IRBuilder<>& builder, std::string_view bytes) {
    writeText(builder, text(bytes), builder.getInt32(static_cast<std::uint32_t>(bytes.size())));
}

void Runtime::writeText(llvm::IRBuilder<>& builder, llvm::Value* bytes, llvm::Value* length) {
    windows.write(builder, windows.streamNumber(builder, Stream::error), bytes, length);
}

void Runtime::stop(llvm::IRBuilder<>& builder) {
    windows.exitProcess(builder, builder.getInt32(runtimeErrorExitCode));
}

llvm::Function* Runtime::errorWriter() {
    if (errorTextWriter) {
        return errorTextWriter;
    }
    llvm::LLVMContext& context = module.getContext();
    errorTextWriter = llvm::Function::Create(
        llvm::FunctionType::get(llvm::Type::getVoidTy(context),
                                {llvm::PointerType::getUnqual(context), llvm::Type::getInt32Ty(context)}, false),
        llvm::Function::InternalLinkage, "caracal.writeError", module);
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context, "entry", errorTextWriter));
    writeText(builder, errorTextWriter->getArg(0), errorTextWriter->getArg(1));
    builder.CreateRetVoid();
    return errorTextWriter;
}

llvm::Function* Runtime::outputWriter() {
    if (outputTextWriter) {
        return outputTextWriter;
    }
    llvm::LLVMContext& context = module.getContext();
    outputTextWriter = llvm::Function::Create(
        llvm::FunctionType::get(llvm::Type::getVoidTy(context),
                                {llvm::PointerType::getUnqual(context), llvm::Type::getInt32Ty(context)}, false),
        llvm::Function::InternalLinkage, "caracal.writeOutput", module);
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context, "entry", outputTextWriter));
    windows.write(builder, windows.streamNumber(builder, Stream::output), outputTextWriter->getArg(0),
                  outputTextWriter->getArg(1));
    builder.CreateRetVoid();
    return outputTextWriter;
}

// Machine code in the runtime's library, which lld links: declared, never merged.
llvm::Function* Runtime::machineCodeFunction(const char* name, llvm::FunctionType* type) {
    auto* function = llvm::cast<llvm::Function>(module.getOrInsertFunction(name, type).getCallee());
    function->setDSOLocal(true);
    return function;
}

void Runtime::callMachineCode(llvm::IRBuilder<>& builder, const std::string& name,
                              const std::vector<llvm::Value*>& arguments) {
    std::vector<llvm::Type*> parameters;
    for (const llvm::Value* argument : arguments) {
        parameters.push_back(argument->getType());
    }
    builder.CreateCall(
        machineCodeFunction(name.c_str(), llvm::FunctionType::get(builder.getVoidTy(), parameters, false)), arguments);
}

// The table is defined by its own object, written after codegen (src/codegen/stack_table.h); __ImageBase by lld.
std::vector<llvm::Value*> Runtime::stackPrinting(llvm::IRBuilder<>& builder) {
    llvm::LLVMContext& context = module.getContext();
    auto external = [&](llvm::StringRef name) {
        auto* global = llvm::cast<llvm::GlobalVariable>(module.getOrInsertGlobal(name, llvm::Type::getInt8Ty(context)));
        global->setDSOLocal(true);
        return global;
    };
    return {external(::runtime::stackTableName), builder.CreatePtrToInt(external("__ImageBase"), builder.getInt64Ty()),
            windows.stackWalking(builder), errorWriter()};
}

void Runtime::printStack(llvm::IRBuilder<>& builder, llvm::Value* place, llvm::Value* placeLength) {
    llvm::Type* pointer = builder.getPtrTy();
    llvm::Function* print = machineCodeFunction(
        "caracalPrintStack",
        llvm::FunctionType::get(builder.getVoidTy(),
                                {pointer, builder.getInt64Ty(), pointer, pointer, pointer, builder.getInt32Ty()},
                                false));
    std::vector<llvm::Value*> arguments = stackPrinting(builder);
    arguments.push_back(place);
    arguments.push_back(placeLength);
    builder.CreateCall(print, arguments);
}

void Runtime::setUpStackOverflow(llvm::IRBuilder<>& start, std::uint32_t roomBytes) {
    windows.keepStackForOverflow(start, roomBytes);
    windows.addExceptionHandler(start, defineStackOverflowHandler());
}

// Windows passes EXCEPTION_POINTERS: the exception's record, whose first field is its code, then the context saved
// where it happened. The size printed is the stack the thread really has.
llvm::Function* Runtime::defineStackOverflowHandler() {
    llvm::LLVMContext& context = module.getContext();
    llvm::Type* pointer = llvm::PointerType::getUnqual(context);
    llvm::Type* i32 = llvm::Type::getInt32Ty(context);
    auto* handler = llvm::Function::Create(llvm::FunctionType::get(i32, {pointer}, false),
                                           llvm::Function::InternalLinkage, "caracal.stackOverflow", module);
    handler->addFnAttr(llvm::Attribute::Cold);
    handler->addFnAttr(llvm::Attribute::NoInline);
    llvm::BasicBlock* entry = llvm::BasicBlock::Create(context, "entry", handler);
    llvm::BasicBlock* overflowed = llvm::BasicBlock::Create(context, "overflowed", handler);
    llvm::BasicBlock* other = llvm::BasicBlock::Create(context, "other", handler);

    llvm::IRBuilder<> builder(entry);
    llvm::Value* pointers = handler->getArg(0);
    llvm::Value* code = builder.CreateLoad(i32, builder.CreateLoad(pointer, pointers));
    builder.CreateCondBr(builder.CreateICmpEQ(code, builder.getInt32(stackOverflowCode)), overflowed, other);

    builder.SetInsertPoint(other);
    builder.CreateRet(builder.getInt32(static_cast<std::uint32_t>(continueSearch)));

    builder.SetInsertPoint(overflowed);
    writeText(builder, std::string(errorStart) + "stack overflow: calls nested too deep for the ");
    llvm::Value* megabytes = builder.CreateUDiv(windows.stackBytes(builder), builder.getInt64(bytesPerMegabyte));
    builder.CreateCall(writeInteger(), {windows.streamNumber(builder, Stream::error), megabytes, builder.getFalse(),
                                        builder.getTrue()});
    writeText(builder, " MB stack\n");
    llvm::Value* faultContext =
        builder.CreateLoad(pointer, builder.CreateConstGEP1_64(builder.getInt8Ty(), pointers, sizeof(void*)));
    llvm::Function* print =
        machineCodeFunction("caracalPrintStackFrom",
                            llvm::FunctionType::get(builder.getVoidTy(),
                                                    {pointer, builder.getInt64Ty(), pointer, pointer, pointer}, false));
    std::vector<llvm::Value*> arguments = stackPrinting(builder);
    arguments.push_back(faultContext);
    builder.CreateCall(print, arguments);
    writeText(builder,
              "help: a function that calls itself needs a case that stops it, like `if n < 2 then return n`\n");
    stop(builder);
    return handler;
}

// Cold, so LLVM moves the code that calls it out of the way; it never returns, so nothing after the call is kept.
llvm::Function* Runtime::errorFunction(const char* name, llvm::ArrayRef<llvm::Type*> parameters) {
    llvm::LLVMContext& context = module.getContext();
    auto* function = llvm::Function::Create(llvm::FunctionType::get(llvm::Type::getVoidTy(context), parameters, false),
                                            llvm::Function::InternalLinkage, name, module);
    function->addFnAttr(llvm::Attribute::Cold);
    function->addFnAttr(llvm::Attribute::NoReturn);
    function->addFnAttr(llvm::Attribute::NoInline);
    llvm::BasicBlock::Create(context, "entry", function);
    return function;
}

void Runtime::callError(llvm::IRBuilder<>& builder, llvm::Function* function, std::vector<llvm::Value*> arguments,
                        std::string_view place) {
    arguments.push_back(text(place));
    arguments.push_back(builder.getInt32(static_cast<std::uint32_t>(place.size())));
    // Merged with another call of it, it would lose its line in the call stack.
    builder.CreateCall(function, arguments)->addFnAttr(llvm::Attribute::NoMerge);
    builder.CreateUnreachable();
}

void Runtime::overflow(llvm::IRBuilder<>& builder, llvm::Value* left, std::string_view operatorText, llvm::Value* right,
                       program::Type type, std::string_view place) {
    const bool isSigned = !program::isUnsigned(type);
    binaryError(builder, {.number = left, .isSigned = isSigned}, operatorText, {.number = right, .isSigned = isSigned},
                doesNotFit(type), place);
}

void Runtime::powerOverflow(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent,
                            bool exponentIsSigned, program::Type type, std::string_view place) {
    binaryError(builder, {.number = number, .isSigned = !program::isUnsigned(type)}, "^",
                {.number = exponent, .isSigned = exponentIsSigned}, doesNotFit(type), place);
}

// "-3 isn't in 0 .. 1074, which `decimals` takes".
void Runtime::printOptionOutside(llvm::IRBuilder<>& builder, llvm::Value* value, bool isSigned,
                                 program::PrintOption option, std::string_view place) {
    const std::string_view name = option == program::PrintOption::decimals ? "decimals" : "width";
    llvm::Value* most = builder.getInt64(static_cast<std::uint64_t>(program::mostOf(option)));
    binaryError(builder, {.number = value, .isSigned = isSigned}, "isn't in 0 ..", {.number = most, .isSigned = true},
                ", which `" + std::string(name) + "` takes\n", place);
}

void Runtime::negativePower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent, program::Type type,
                            std::string_view place) {
    binaryError(builder, {.number = number, .isSigned = !program::isUnsigned(type)}, "^",
                {.number = exponent, .isSigned = true}, " isn't a whole number; make the base a decimal\n", place);
}

/*
 * caracal.binaryError(left, leftIsSigned, operator, operatorLength, right, rightIsSigned, ending, endingLength, place,
 * placeLength): "… left + right doesn't fit in u8". One function for every type and ending, the words handed in, so a
 * program has one however many types it uses.
 */
void Runtime::binaryError(llvm::IRBuilder<>& builder, SignedNumber left, std::string_view operatorText,
                          SignedNumber right, std::string_view ending, std::string_view place) {
    if (!binaryErrorFunction) {
        llvm::Type* i64 = builder.getInt64Ty();
        llvm::Type* i1 = builder.getInt1Ty();
        llvm::Type* i32 = builder.getInt32Ty();
        llvm::Type* pointer = builder.getPtrTy();
        binaryErrorFunction =
            errorFunction("caracal.binaryError", {i64, i1, pointer, i32, i64, i1, pointer, i32, pointer, i32});
        llvm::Function* function = binaryErrorFunction;
        llvm::IRBuilder<> body(&function->getEntryBlock());
        llvm::Value* stream = windows.streamNumber(body, Stream::error);
        writeText(body, errorStart);
        body.CreateCall(writeInteger(), {stream, function->getArg(0), body.getFalse(), function->getArg(1)});
        writeText(body, function->getArg(2), function->getArg(3));
        body.CreateCall(writeInteger(), {stream, function->getArg(4), body.getFalse(), function->getArg(5)});
        writeText(body, function->getArg(6), function->getArg(7));
        printStack(body, function->getArg(8), function->getArg(9));
        stop(body);
    }
    const std::string spaced = " " + std::string(operatorText) + " ";
    callError(builder, binaryErrorFunction,
              {left.number, builder.getInt1(left.isSigned), text(spaced),
               builder.getInt32(static_cast<std::uint32_t>(spaced.size())), right.number,
               builder.getInt1(right.isSigned), text(ending),
               builder.getInt32(static_cast<std::uint32_t>(ending.size()))},
              place);
}

// caracalWholePower or caracalUnsignedPower (src/runtime/power.cpp), the answer through a slot in the frame.
std::pair<llvm::Value*, llvm::Value*> Runtime::wholePower(llvm::IRBuilder<>& builder, llvm::Value* number,
                                                          llvm::Value* exponent, program::Type type) {
    llvm::Type* i64 = builder.getInt64Ty();
    llvm::Type* pointer = builder.getPtrTy();
    llvm::Value* slot = frameSlot(builder, i64);
    llvm::Value* fits = nullptr;
    if (program::isUnsigned(type)) {
        llvm::FunctionType* signature = llvm::FunctionType::get(builder.getInt32Ty(), {i64, i64, i64, pointer}, false);
        llvm::Value* largest = builder.getInt64(program::largestOf(type));
        fits =
            builder.CreateCall(libraryFunction("caracalUnsignedPower", signature), {number, exponent, largest, slot});
    } else {
        llvm::FunctionType* signature =
            llvm::FunctionType::get(builder.getInt32Ty(), {i64, i64, i64, i64, pointer}, false);
        llvm::Value* smallest = builder.getInt64(static_cast<std::uint64_t>(program::smallestOf(type)));
        llvm::Value* largest = builder.getInt64(program::largestOf(type));
        fits = builder.CreateCall(libraryFunction("caracalWholePower", signature),
                                  {number, exponent, smallest, largest, slot});
    }
    return {builder.CreateLoad(i64, slot), builder.CreateICmpNE(fits, builder.getInt32(0))};
}

llvm::Value* Runtime::wrappedPower(llvm::IRBuilder<>& builder, llvm::Value* number, llvm::Value* exponent) {
    llvm::Type* i64 = builder.getInt64Ty();
    return builder.CreateCall(libraryFunction("caracalWrappedPower", llvm::FunctionType::get(i64, {i64, i64}, false)),
                              {number, exponent});
}

// caracal.negationOverflow(number, ending, endingLength, place, placeLength): "… -(number) doesn't fit in i8". Only
// signed types reach it: negating an unsigned one is refused while checking.
void Runtime::negationOverflow(llvm::IRBuilder<>& builder, llvm::Value* number, program::Type type,
                               std::string_view place) {
    if (!negationError) {
        llvm::Type* pointer = builder.getPtrTy();
        llvm::Type* i32 = builder.getInt32Ty();
        negationError = errorFunction("caracal.negationOverflow", {builder.getInt64Ty(), pointer, i32, pointer, i32});
        llvm::IRBuilder<> body(&negationError->getEntryBlock());
        writeText(body, std::string(errorStart) + "-(");
        body.CreateCall(writeInteger(), {windows.streamNumber(body, Stream::error), negationError->getArg(0),
                                         body.getFalse(), body.getTrue()});
        writeText(body, negationError->getArg(1), negationError->getArg(2));
        printStack(body, negationError->getArg(3), negationError->getArg(4));
        stop(body);
    }
    const std::string ending = ")" + doesNotFit(type);
    callError(builder, negationError,
              {number, text(ending), builder.getInt32(static_cast<std::uint32_t>(ending.size()))}, place);
}

// caracal.conversionOverflow(number, isSigned, ending, endingLength, place, placeLength): "… 300 doesn't fit in u8".
void Runtime::conversionOverflow(llvm::IRBuilder<>& builder, llvm::Value* number, bool isSigned, program::Type type,
                                 std::string_view place) {
    if (!conversionError) {
        llvm::Type* pointer = builder.getPtrTy();
        llvm::Type* i32 = builder.getInt32Ty();
        conversionError = errorFunction("caracal.conversionOverflow",
                                        {builder.getInt64Ty(), builder.getInt1Ty(), pointer, i32, pointer, i32});
        llvm::IRBuilder<> body(&conversionError->getEntryBlock());
        writeText(body, errorStart);
        body.CreateCall(writeInteger(), {windows.streamNumber(body, Stream::error), conversionError->getArg(0),
                                         body.getFalse(), conversionError->getArg(1)});
        writeText(body, conversionError->getArg(2), conversionError->getArg(3));
        printStack(body, conversionError->getArg(4), conversionError->getArg(5));
        stop(body);
    }
    const std::string ending = doesNotFit(type);
    callError(
        builder, conversionError,
        {number, builder.getInt1(isSigned), text(ending), builder.getInt32(static_cast<std::uint32_t>(ending.size()))},
        place);
}

// caracal.decimalDoesntFit or caracal.f32DoesntFit(number, ending, endingLength, place, placeLength): "… 1e30 doesn't
// fit in i64", the decimal written as `print` writes it.
void Runtime::decimalDoesntFit(llvm::IRBuilder<>& builder, llvm::Value* number, program::Type decimalType,
                               program::Type type, std::string_view place) {
    const bool isF32 = decimalType == program::Type::f32;
    llvm::Function*& function = isF32 ? f32Error : decimalError;
    if (!function) {
        llvm::Type* pointer = builder.getPtrTy();
        llvm::Type* i32 = builder.getInt32Ty();
        function = errorFunction(isF32 ? "caracal.f32DoesntFit" : "caracal.decimalDoesntFit",
                                 {number->getType(), pointer, i32, pointer, i32});
        llvm::IRBuilder<> body(&function->getEntryBlock());
        writeText(body, errorStart);
        body.CreateCall(writeDecimal(decimalType),
                        {windows.streamNumber(body, Stream::error), function->getArg(0), body.getFalse()});
        writeText(body, function->getArg(1), function->getArg(2));
        printStack(body, function->getArg(3), function->getArg(4));
        stop(body);
    }
    const std::string ending = doesNotFit(type);
    callError(builder, function, {number, text(ending), builder.getInt32(static_cast<std::uint32_t>(ending.size()))},
              place);
}

/*
 * caracal.emptyClamp, caracal.emptyClampDecimal or caracal.emptyClampF32(start, end[, isSigned], form, formLength,
 * place, placeLength): "… can't clamp to an empty interval, 10 .. 3". The form, ` .. ` or one with a `<`, is picked
 * while running, as a variable holds any of the four.
 */
void Runtime::emptyClamp(llvm::IRBuilder<>& builder, llvm::Value* start, llvm::Value* end, program::Type element,
                         llvm::Value* openStart, llvm::Value* openEnd, std::string_view place) {
    const bool decimal = program::isDecimal(element);
    llvm::Function*& function = !decimal                        ? emptyClampWhole
                                : element == program::Type::f32 ? emptyClampF32
                                                                : emptyClampDecimal;
    llvm::Type* pointer = builder.getPtrTy();
    llvm::Type* i32 = builder.getInt32Ty();
    if (!function) {
        std::vector<llvm::Type*> parameters = {start->getType(), end->getType()};
        if (!decimal) {
            parameters.push_back(builder.getInt1Ty());
        }
        const std::size_t form = parameters.size();
        parameters.insert(parameters.end(), {pointer, i32, pointer, i32});
        function = errorFunction(!decimal                        ? "caracal.emptyClamp"
                                 : element == program::Type::f32 ? "caracal.emptyClampF32"
                                                                 : "caracal.emptyClampDecimal",
                                 parameters);
        llvm::IRBuilder<> body(&function->getEntryBlock());
        llvm::Value* stream = windows.streamNumber(body, Stream::error);
        writeText(body, std::string(errorStart) + "can't clamp to an empty interval, ");
        const auto writeEnd = [&](llvm::Value* number) {
            if (decimal) {
                body.CreateCall(writeDecimal(element), {stream, number, body.getFalse()});
            } else {
                body.CreateCall(writeInteger(), {stream, number, body.getFalse(), function->getArg(2)});
            }
        };
        writeEnd(function->getArg(0));
        writeText(body, function->getArg(static_cast<unsigned>(form)),
                  function->getArg(static_cast<unsigned>(form + 1)));
        writeEnd(function->getArg(1));
        writeText(body, "\n");
        printStack(body, function->getArg(static_cast<unsigned>(form + 2)),
                   function->getArg(static_cast<unsigned>(form + 3)));
        stop(body);
    }
    std::vector<llvm::Value*> arguments = {start, end};
    if (!decimal) {
        arguments.push_back(builder.getInt1(!program::isUnsigned(element)));
    }
    const auto [form, formLength] = intervalForm(builder, openStart, openEnd);
    arguments.push_back(form);
    arguments.push_back(formLength);
    callError(builder, function, arguments, place);
}

// An interval's operator with a space each side, ` .. ` or one with a `<`, and its length, picked while running.
std::pair<llvm::Value*, llvm::Value*> Runtime::intervalForm(llvm::IRBuilder<>& builder, llvm::Value* openStart,
                                                            llvm::Value* openEnd) {
    const auto picked = [&](std::string_view open, std::string_view closed, llvm::Value* isOpen) {
        return std::pair{builder.CreateSelect(isOpen, text(open), text(closed)),
                         builder.CreateSelect(isOpen, builder.getInt32(static_cast<std::uint32_t>(open.size())),
                                              builder.getInt32(static_cast<std::uint32_t>(closed.size())))};
    };
    const auto [leftOut, leftOutLength] = picked(" <..< ", " <.. ", openEnd);
    const auto [keptIn, keptInLength] = picked(" ..< ", " .. ", openEnd);
    return {builder.CreateSelect(openStart, leftOut, keptIn),
            builder.CreateSelect(openStart, leftOutLength, keptInLength)};
}

/*
 * caracal.windowOutOfRange(start, end, isSigned, form, formLength, length, place, placeLength): "… slice 7 .. 6 is out
 * of range for a list of length 5", the ends as written, each widened to an i64.
 */
void Runtime::windowOutOfRange(llvm::IRBuilder<>& builder, llvm::Value* start, llvm::Value* end, bool isSigned,
                               llvm::Value* openStart, llvm::Value* openEnd, llvm::Value* length,
                               std::string_view place) {
    if (!windowError) {
        llvm::Type* i64 = builder.getInt64Ty();
        llvm::Type* i32 = builder.getInt32Ty();
        llvm::Type* pointer = builder.getPtrTy();
        windowError =
            errorFunction("caracal.windowOutOfRange", {i64, i64, builder.getInt1Ty(), pointer, i32, i64, pointer, i32});
        llvm::IRBuilder<> body(&windowError->getEntryBlock());
        llvm::Value* stream = windows.streamNumber(body, Stream::error);
        writeText(body, std::string(errorStart) + "slice ");
        body.CreateCall(writeInteger(), {stream, windowError->getArg(0), body.getFalse(), windowError->getArg(2)});
        writeText(body, windowError->getArg(3), windowError->getArg(4));
        body.CreateCall(writeInteger(), {stream, windowError->getArg(1), body.getFalse(), windowError->getArg(2)});
        writeText(body, " is out of range for a list of length ");
        body.CreateCall(writeInteger(), {stream, windowError->getArg(5), body.getFalse(), body.getTrue()});
        writeText(body, "\n");
        printStack(body, windowError->getArg(6), windowError->getArg(7));
        stop(body);
    }
    const auto [form, formLength] = intervalForm(builder, openStart, openEnd);
    callError(builder, windowError, {start, end, builder.getInt1(isSigned), form, formLength, length}, place);
}

// caracal.windowLengthMismatch(windowLength, givenLength, place, placeLength).
void Runtime::windowLengthMismatch(llvm::IRBuilder<>& builder, llvm::Value* windowLength, llvm::Value* givenLength,
                                   std::string_view place) {
    if (!windowLengthError) {
        llvm::Type* i64 = builder.getInt64Ty();
        windowLengthError =
            errorFunction("caracal.windowLengthMismatch", {i64, i64, builder.getPtrTy(), builder.getInt32Ty()});
        llvm::IRBuilder<> body(&windowLengthError->getEntryBlock());
        llvm::Value* stream = windows.streamNumber(body, Stream::error);
        writeText(body, std::string(errorStart) + "the slice holds ");
        body.CreateCall(writeInteger(), {stream, windowLengthError->getArg(0), body.getFalse(), body.getTrue()});
        writeText(body, " elements, but the list written in has ");
        body.CreateCall(writeInteger(), {stream, windowLengthError->getArg(1), body.getFalse(), body.getTrue()});
        writeText(body, "\n");
        printStack(body, windowLengthError->getArg(2), windowLengthError->getArg(3));
        stop(body);
    }
    callError(builder, windowLengthError, {windowLength, givenLength}, place);
}

// "2 elements", "1 element", `counted` being " elements".
void Runtime::writeCount(llvm::IRBuilder<>& builder, llvm::Value* count, std::string_view counted) {
    builder.CreateCall(writeInteger(),
                       {windows.streamNumber(builder, Stream::error), count, builder.getFalse(), builder.getTrue()});
    // One is written without the last letter.
    const auto length = static_cast<std::uint32_t>(counted.size());
    llvm::Value* isOne = builder.CreateICmpEQ(count, builder.getInt64(1));
    writeText(builder, text(counted),
              builder.CreateSelect(isOne, builder.getInt32(length - 1), builder.getInt32(length)));
}

// caracal.lengthsDiffer(before, beforeLength, left, between, betweenLength, right, place, placeLength).
void Runtime::lengthsDiffer(llvm::IRBuilder<>& builder, std::string_view before, llvm::Value* left,
                            std::string_view between, llvm::Value* right, std::string_view place) {
    if (!lengthsError) {
        llvm::Type* pointer = builder.getPtrTy();
        llvm::Type* i32 = builder.getInt32Ty();
        llvm::Type* i64 = builder.getInt64Ty();
        lengthsError = errorFunction("caracal.lengthsDiffer", {pointer, i32, i64, pointer, i32, i64, pointer, i32});
        llvm::IRBuilder<> body(&lengthsError->getEntryBlock());
        llvm::Value* stream = windows.streamNumber(body, Stream::error);
        writeText(body, errorStart);
        writeText(body, lengthsError->getArg(0), lengthsError->getArg(1));
        writeCount(body, lengthsError->getArg(2), " elements");
        writeText(body, lengthsError->getArg(3), lengthsError->getArg(4));
        body.CreateCall(writeInteger(), {stream, lengthsError->getArg(5), body.getFalse(), body.getTrue()});
        writeText(body, "\n");
        printStack(body, lengthsError->getArg(6), lengthsError->getArg(7));
        stop(body);
    }
    const auto length = [&](std::string_view bytes) {
        return builder.getInt32(static_cast<std::uint32_t>(bytes.size()));
    };
    callError(builder, lengthsError, {text(before), length(before), left, text(between), length(between), right},
              place);
}

// caracal.pointsDiffer(before, now, place, placeLength).
void Runtime::pointsDiffer(llvm::IRBuilder<>& builder, llvm::Value* before, llvm::Value* now, std::string_view place) {
    if (!pointsError) {
        llvm::Type* i64 = builder.getInt64Ty();
        pointsError = errorFunction("caracal.pointsDiffer", {i64, i64, builder.getPtrTy(), builder.getInt32Ty()});
        llvm::IRBuilder<> body(&pointsError->getEntryBlock());
        writeText(body, std::string(errorStart) + "the animation's `plot` gave ");
        writeCount(body, pointsError->getArg(0), " points");
        writeText(body, ", then ");
        body.CreateCall(writeInteger(), {windows.streamNumber(body, Stream::error), pointsError->getArg(1),
                                         body.getFalse(), body.getTrue()});
        writeText(body, "\n");
        printStack(body, pointsError->getArg(2), pointsError->getArg(3));
        stop(body);
    }
    callError(builder, pointsError, {before, now}, place);
}

void Runtime::nothingToCompare(llvm::IRBuilder<>& builder, std::string_view message, std::string_view place) {
    textError(builder, emptyError, "caracal.nothingToCompare", "", message, place);
}

// `before`, then the steps: `a[1][0]`. caracal.writeStep(step) writes one, nothing for -1.
void Runtime::writeSteps(llvm::IRBuilder<>& builder, std::string_view before, const std::vector<llvm::Value*>& steps) {
    if (!stepWriter) {
        llvm::LLVMContext& context = module.getContext();
        stepWriter = llvm::Function::Create(llvm::FunctionType::get(builder.getVoidTy(), {builder.getInt64Ty()}, false),
                                            llvm::Function::InternalLinkage, "caracal.writeStep", module);
        stepWriter->addFnAttr(llvm::Attribute::Cold);
        stepWriter->addFnAttr(llvm::Attribute::NoInline);
        auto* write = llvm::BasicBlock::Create(context, "write", stepWriter);
        auto* done = llvm::BasicBlock::Create(context, "done", stepWriter);
        llvm::IRBuilder<> body(llvm::BasicBlock::Create(context, "entry", stepWriter, write));
        body.CreateCondBr(body.CreateICmpSLT(stepWriter->getArg(0), body.getInt64(0)), done, write);
        body.SetInsertPoint(write);
        writeText(body, "[");
        body.CreateCall(writeInteger(), {windows.streamNumber(body, Stream::error), stepWriter->getArg(0),
                                         body.getFalse(), body.getTrue()});
        writeText(body, "]");
        body.CreateBr(done);
        body.SetInsertPoint(done);
        body.CreateRetVoid();
    }
    builder.CreateCall(errorWriter(), {text(before), builder.getInt32(static_cast<std::uint32_t>(before.size()))});
    for (llvm::Value* step : steps) {
        builder.CreateCall(stepWriter, {step});
    }
}

/*
 * The message up to its last steps is written where it stops, as how many steps there are is the types' to say; its end
 * by caracal.rowLengthsDiffer(leftCount, leftCountLength, left, ...), which never returns.
 */
void Runtime::rowLengthsDiffer(llvm::IRBuilder<>& builder, const program::RowCheck& told,
                               const std::vector<llvm::Value*>& steps, llvm::Value* left, llvm::Value* right,
                               std::string_view place) {
    if (!rowLengthsEnd) {
        llvm::Type* i32 = builder.getInt32Ty();
        llvm::Type* pointer = builder.getPtrTy();
        rowLengthsEnd = errorFunction("caracal.rowLengthsDiffer", {pointer, i32, builder.getInt64Ty(), pointer, i32});
        llvm::IRBuilder<> body(&rowLengthsEnd->getEntryBlock());
        writeText(body, rowLengthsEnd->getArg(0), rowLengthsEnd->getArg(1));
        body.CreateCall(writeInteger(), {windows.streamNumber(body, Stream::error), rowLengthsEnd->getArg(2),
                                         body.getFalse(), body.getTrue()});
        writeText(body, "\n");
        printStack(body, rowLengthsEnd->getArg(3), rowLengthsEnd->getArg(4));
        stop(body);
    }
    const auto length = [&](std::string_view bytes) {
        return builder.getInt32(static_cast<std::uint32_t>(bytes.size()));
    };
    writeSteps(builder, std::string(errorStart) + told.before, steps);
    builder.CreateCall(errorWriter(), {text(told.leftCount), length(told.leftCount)});
    writeCount(builder, left, " elements");
    writeSteps(builder, told.between, steps);
    callError(builder, rowLengthsEnd, {text(told.rightCount), length(told.rightCount), right}, place);
}

void Runtime::rowsEmpty(llvm::IRBuilder<>& builder, const program::RowCheck& told,
                        const std::vector<llvm::Value*>& steps, std::string_view place) {
    if (!rowsEmptyEnd) {
        llvm::Type* i32 = builder.getInt32Ty();
        llvm::Type* pointer = builder.getPtrTy();
        rowsEmptyEnd = errorFunction("caracal.rowsEmpty", {pointer, i32, pointer, i32});
        llvm::IRBuilder<> body(&rowsEmptyEnd->getEntryBlock());
        writeText(body, rowsEmptyEnd->getArg(0), rowsEmptyEnd->getArg(1));
        writeText(body, "\n");
        printStack(body, rowsEmptyEnd->getArg(2), rowsEmptyEnd->getArg(3));
        stop(body);
    }
    writeSteps(builder, std::string(errorStart) + told.before, steps);
    std::string_view last = told.emptyBetween;
    if (!told.emptyAfter.empty()) {
        writeSteps(builder, told.emptyBetween, steps);
        last = told.emptyAfter;
    }
    callError(builder, rowsEmptyEnd, {text(last), builder.getInt32(static_cast<std::uint32_t>(last.size()))}, place);
}

// name(place, placeLength).
void Runtime::plainError(llvm::IRBuilder<>& builder, llvm::Function*& function, const char* name,
                         std::string_view message, std::string_view place) {
    if (!function) {
        function = errorFunction(name, {builder.getPtrTy(), builder.getInt32Ty()});
        llvm::IRBuilder<> body(&function->getEntryBlock());
        writeText(body, std::string(errorStart) + std::string(message) + "\n");
        printStack(body, function->getArg(0), function->getArg(1));
        stop(body);
    }
    callError(builder, function, {}, place);
}

void Runtime::divisionByZero(llvm::IRBuilder<>& builder, std::string_view place) {
    plainError(builder, divisionError, "caracal.divisionByZero", "division by zero", place);
}

void Runtime::textError(llvm::IRBuilder<>& builder, llvm::Function*& function, const char* name, std::string_view start,
                        std::string_view message, std::string_view place) {
    if (!function) {
        llvm::Type* pointer = builder.getPtrTy();
        llvm::Type* i32 = builder.getInt32Ty();
        function = errorFunction(name, {pointer, i32, pointer, i32});
        llvm::IRBuilder<> body(&function->getEntryBlock());
        writeText(body, std::string(errorStart) + std::string(start));
        writeText(body, function->getArg(0), function->getArg(1));
        writeText(body, "\n");
        printStack(body, function->getArg(2), function->getArg(3));
        stop(body);
    }
    callError(builder, function, {text(message), builder.getInt32(static_cast<std::uint32_t>(message.size()))}, place);
}

void Runtime::checkFailed(llvm::IRBuilder<>& builder, std::string_view condition, std::string_view place) {
    textError(builder, checkError, "caracal.checkFailed", "check failed: ", condition, place);
}

void Runtime::samePlace(llvm::IRBuilder<>& builder, std::string_view message, std::string_view place) {
    textError(builder, placeError, "caracal.samePlace", "", message, place);
}

void Runtime::sameElement(llvm::IRBuilder<>& builder, std::string_view before, llvm::Value* position,
                          std::string_view after, std::string_view place) {
    if (!elementError) {
        llvm::Type* pointer = builder.getPtrTy();
        llvm::Type* i32 = builder.getInt32Ty();
        elementError =
            errorFunction("caracal.sameElement", {pointer, i32, builder.getInt64Ty(), pointer, i32, pointer, i32});
        llvm::IRBuilder<> body(&elementError->getEntryBlock());
        writeText(body, std::string(errorStart));
        writeText(body, elementError->getArg(0), elementError->getArg(1));
        // Inside its list, so never below 0.
        body.CreateCall(writeInteger(), {windows.streamNumber(body, Stream::error), elementError->getArg(2),
                                         body.getFalse(), body.getFalse()});
        writeText(body, elementError->getArg(3), elementError->getArg(4));
        writeText(body, "\n");
        printStack(body, elementError->getArg(5), elementError->getArg(6));
        stop(body);
    }
    const auto length = [&](std::string_view bytes) {
        return builder.getInt32(static_cast<std::uint32_t>(bytes.size()));
    };
    callError(builder, elementError, {text(before), length(before), position, text(after), length(after)}, place);
}

void Runtime::indexOutOfRange(llvm::IRBuilder<>& builder, llvm::Value* index, bool isSigned, llvm::Value* length,
                              std::string_view place) {
    if (!indexError) {
        llvm::Type* i64 = builder.getInt64Ty();
        indexError = errorFunction("caracal.indexOutOfRange",
                                   {i64, builder.getInt1Ty(), i64, builder.getPtrTy(), builder.getInt32Ty()});
        llvm::IRBuilder<> body(&indexError->getEntryBlock());
        llvm::Value* stream = windows.streamNumber(body, Stream::error);
        writeText(body, std::string(errorStart) + "index ");
        body.CreateCall(writeInteger(), {stream, indexError->getArg(0), body.getFalse(), indexError->getArg(1)});
        writeText(body, " is out of range for a list of length ");
        body.CreateCall(writeInteger(), {stream, indexError->getArg(2), body.getFalse(), body.getTrue()});
        writeText(body, "\n");
        printStack(body, indexError->getArg(3), indexError->getArg(4));
        stop(body);
    }
    callError(builder, indexError, {index, builder.getInt1(isSigned), length}, place);
}

void Runtime::negativeCount(llvm::IRBuilder<>& builder, llvm::Value* count, std::string_view place) {
    if (!countError) {
        countError =
            errorFunction("caracal.negativeCount", {builder.getInt64Ty(), builder.getPtrTy(), builder.getInt32Ty()});
        llvm::IRBuilder<> body(&countError->getEntryBlock());
        writeText(body, std::string(errorStart) + "`reserve` takes how many elements, 0 or more, but this is ");
        body.CreateCall(writeInteger(), {windows.streamNumber(body, Stream::error), countError->getArg(0),
                                         body.getFalse(), body.getTrue()});
        writeText(body, "\n");
        printStack(body, countError->getArg(1), countError->getArg(2));
        stop(body);
    }
    callError(builder, countError, {count}, place);
}

void Runtime::zeroStep(llvm::IRBuilder<>& builder, std::string_view place) {
    plainError(builder, zeroStepError, "caracal.zeroStep", "a range's step can't be 0", place);
}

} // namespace lower
