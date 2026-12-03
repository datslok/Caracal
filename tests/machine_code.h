#pragma once

#include <llvm/ADT/ArrayRef.h>
#include <llvm/MC/MCAsmInfo.h>
#include <llvm/MC/MCContext.h>
#include <llvm/MC/MCDisassembler/MCDisassembler.h>
#include <llvm/MC/MCInst.h>
#include <llvm/MC/MCInstrDesc.h>
#include <llvm/MC/MCInstrInfo.h>
#include <llvm/MC/MCRegisterInfo.h>
#include <llvm/MC/MCSubtargetInfo.h>
#include <llvm/TargetParser/Triple.h>

#include <cstdint>
#include <memory>
#include <optional>

// LLVM's x86-64 disassembler, for tests that read the machine code a program was built into.
class Disassembler {
public:
    struct Decoded {
        llvm::MCInst instruction;
        std::uint64_t size = 0;
        const llvm::MCInstrDesc* description = nullptr;
    };

    Disassembler();

    // The instruction at the offset; nothing when the bytes aren't one.
    std::optional<Decoded> decode(llvm::ArrayRef<std::uint8_t> code, std::uint64_t offset) const;

    const llvm::MCRegisterInfo& registers() const {
        return *registerInfo;
    }

    unsigned stackPointer() const {
        return stackPointerRegister;
    }

private:
    const llvm::Triple triple{"x86_64-pc-windows-msvc"};
    std::unique_ptr<llvm::MCRegisterInfo> registerInfo;
    std::unique_ptr<llvm::MCAsmInfo> assembly;
    std::unique_ptr<llvm::MCSubtargetInfo> subtarget;
    std::unique_ptr<llvm::MCInstrInfo> instructions;
    std::unique_ptr<llvm::MCContext> context;
    std::unique_ptr<llvm::MCDisassembler> disassembler;
    unsigned stackPointerRegister = 0;
};
