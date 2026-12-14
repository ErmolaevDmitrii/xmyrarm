#include "arm64/machine_ir/verify_encodable_pass.hpp"

namespace xmyrarm {
namespace arm64 {

static bool hasVirtualRegister(const Operand& operand) {
    if (const auto* reg = std::get_if<RegisterOperand>(&operand)) {
        return reg->isVirtualRegister();
    }
    if (const auto* shifted = std::get_if<ShiftedRegisterOperand>(&operand)) {
        return shifted->reg.isVirtualRegister();
    }
    if (const auto* extended = std::get_if<ExtendedRegisterOperand>(&operand)) {
        return extended->reg.isVirtualRegister();
    }
    if (const auto* memory = std::get_if<MemoryOperand>(&operand)) {
        if (const auto* shifted = std::get_if<ShiftedRegisterOperand>(&memory->offset)) {
            return memory->base.isVirtualRegister() || shifted->reg.isVirtualRegister();
        }
        if (const auto* extended = std::get_if<ExtendedRegisterOperand>(&memory->offset)) {
            return memory->base.isVirtualRegister() || extended->reg.isVirtualRegister();
        }
        return memory->base.isVirtualRegister();
    }
    return false;
}

PassResult ARM64VerifyEncodablePass::run(ARM64MachineIRBlock& block) {
    const auto instructions = block.getInstructions();
    for (std::size_t index = 0; index < instructions.size(); ++index) {
        const auto& instruction = instructions[index];
        if (!instruction.validateInstruction()) {
            return std::unexpected(PassError{PassErrorCode::InvalidInstruction, index});
        }

        switch (instruction.getLayout()) {
            case OperandLayout::GUEST_TARGET:
            case OperandLayout::COND_GUEST_TARGET:
                return std::unexpected(PassError{PassErrorCode::UnresolvedBranchTarget, index});
            case OperandLayout::REG_GUEST_MEM:
            case OperandLayout::REG_GUEST_REG:
            case OperandLayout::GUEST_SYSCALL:
                return std::unexpected(PassError{PassErrorCode::UnresolvedGuestOperand, index});
            default:
                break;
        }
        for (const auto& operand : instruction.getOperands()) {
            if (hasVirtualRegister(operand)) {
                return std::unexpected(PassError{PassErrorCode::UnresolvedVirtualRegister, index});
            }
        }
    }

    if (block.getGuestFallthroughPC()) {
        return std::unexpected(PassError{PassErrorCode::UnresolvedBranchTarget, std::nullopt});
    }
    return {};
}

}
}
