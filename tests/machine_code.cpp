#include "machine_code.h"

#include <llvm-c/Target.h>
#include <llvm/MC/MCTargetOptions.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/raw_ostream.h>

#include <stdexcept>
#include <string>

Disassembler::Disassembler() {
    LLVMInitializeX86TargetInfo();
    LLVMInitializeX86TargetMC();
    LLVMInitializeX86Disassembler();
    std::string error;
    const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, error);
    if (!target) {
        throw std::logic_error("no x86 target: " + error);
    }
    registerInfo.reset(target->createMCRegInfo(triple));
    assembly.reset(target->createMCAsmInfo(*registerInfo, triple, llvm::MCTargetOptions()));
    subtarget.reset(target->createMCSubtargetInfo(triple, "", ""));
    instructions.reset(target->createMCInstrInfo());
    context = std::make_unique<llvm::MCContext>(triple, *assembly, *registerInfo, *subtarget);
    disassembler.reset(target->createMCDisassembler(*subtarget, *context));
    for (unsigned reg = 1; reg < registerInfo->getNumRegs(); ++reg) {
        if (llvm::StringRef(registerInfo->getName(reg)) == "RSP") {
            stackPointerRegister = reg;
        }
    }
}

std::optional<Disassembler::Decoded> Disassembler::decode(llvm::ArrayRef<std::uint8_t> code,
                                                          std::uint64_t offset) const {
    Decoded decoded;
    if (disassembler->getInstruction(decoded.instruction, decoded.size, code.slice(offset), offset, llvm::nulls()) !=
        llvm::MCDisassembler::Success) {
        return std::nullopt;
    }
    decoded.description = &instructions->get(decoded.instruction.getOpcode());
    return decoded;
}
