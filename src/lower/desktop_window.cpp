// The runtime's functions for a window on the screen, called (docs/architecture/desktop-window.md).

#include "lower/body.h"

#include "program/window_functions.h"
#include "runtime/desktop_window.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>

#include <string>
#include <vector>

namespace lower {

using program::Type;

llvm::Value* BodyLowerer::windowFunction(const program::Instruction& instruction) {
    const auto function = static_cast<program::WindowFunction>(instruction.second);
    if (function == program::WindowFunction::stopIfClosed || function == program::WindowFunction::clockMoved) {
        stopAnimation(function, instruction);
        return nullptr;
    }
    if (function == program::WindowFunction::samePoints) {
        stopIfPointsDiffer(instruction);
        return nullptr;
    }
    const program::WindowFunctionRow& row = program::windowFunctions[instruction.second];
    std::vector<llvm::Value*> arguments;
    if (function == program::WindowFunction::open) {
        arguments = {parts.runtime.desktopCalls(builder), builder.getInt32(parts.options.showWindows ? 1 : 0),
                     builder.getInt32(static_cast<std::uint32_t>(parts.options.windowFrames))};
    }
    for (std::size_t index = 0; index < row.parameters.size(); ++index) {
        arguments.push_back(valueOf(parts.program.arguments[instruction.first + index].value));
    }
    llvm::Type* gives = row.gives == Type::i64       ? builder.getInt64Ty()
                        : row.gives == Type::boolean ? builder.getInt32Ty()
                                                     : builder.getVoidTy();
    llvm::Value* answer = parts.runtime.callWindowFunction(builder, std::string(row.name), gives, arguments);
    return row.gives == Type::boolean ? builder.CreateICmpNE(answer, builder.getInt32(0)) : answer;
}

void BodyLowerer::stopAnimation(program::WindowFunction function, const program::Instruction& instruction) {
    llvm::Value* answer = valueOf(parts.program.arguments[instruction.first].value);
    if (function == program::WindowFunction::stopIfClosed) {
        llvm::BasicBlock* fine = startFailure(answer);
        parts.runtime.stopClosed(builder);
        enter(fine);
        return;
    }
    llvm::BasicBlock* fine = startFailure(builder.CreateNot(answer));
    parts.runtime.samePlace(builder, "a step of the animation didn't move its `time` forward", place(instruction.at));
    enter(fine);
}

void BodyLowerer::stopIfPointsDiffer(const program::Instruction& instruction) {
    llvm::Value* before = valueOf(parts.program.arguments[instruction.first].value);
    llvm::Value* now = valueOf(parts.program.arguments[instruction.first + 1].value);
    llvm::BasicBlock* fine = startFailure(builder.CreateICmpNE(before, now));
    parts.runtime.pointsDiffer(builder, before, now, place(instruction.at));
    enter(fine);
}

void Runtime::stopClosed(llvm::IRBuilder<>& builder) {
    writeText(builder, "the window was closed before the animation's `until` was true, so the program stops\n");
    windows.exitProcess(builder, builder.getInt32(0));
}

llvm::Value* Runtime::callWindowFunction(llvm::IRBuilder<>& builder, const std::string& name, llvm::Type* gives,
                                         const std::vector<llvm::Value*>& arguments) {
    std::vector<llvm::Type*> parameters;
    for (const llvm::Value* argument : arguments) {
        parameters.push_back(argument->getType());
    }
    return builder.CreateCall(machineCodeFunction(name.c_str(), llvm::FunctionType::get(gives, parameters, false)),
                              arguments);
}

// Filled where a window is opened: an imported function's address is read from the import table while running.
llvm::Value* Runtime::desktopCalls(llvm::IRBuilder<>& builder) {
    llvm::GlobalVariable* calls = module.getNamedGlobal("caracal.desktopCalls");
    if (calls == nullptr) {
        llvm::Type* type = llvm::ArrayType::get(builder.getPtrTy(), std::size(::runtime::desktopCallNames));
        calls = new llvm::GlobalVariable(module, type, false, llvm::GlobalValue::InternalLinkage,
                                         llvm::ConstantAggregateZero::get(type), "caracal.desktopCalls");
    }
    windows.storeDesktopCalls(builder, calls);
    return calls;
}

} // namespace lower
