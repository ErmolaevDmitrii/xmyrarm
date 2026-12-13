#include "arm64/encoder/encoder.hpp"

namespace xmyrarm {
namespace arm64 {

[[nodiscard]]
static constexpr EncodeResult fail(EncodeError error) noexcept {
    return std::unexpected(error);
}
EncodeResult
ARM64Encoder::encode(
    const Instruction& instruction
) const {
    if (instruction.architecture() != Architecture::arm64) {
        return fail(EncodeError::UnsupportedInstruction);
    }

    const ARM64Instruction *armInstr =
        dynamic_cast<const ARM64Instruction*>(&instruction);

    if (armInstr == nullptr) {
        return fail(EncodeError::InvalidInstruction);
    }

    if(!armInstr->validateInstruction().has_value()) {
        return fail(EncodeError::InvalidInstruction);
    }

    switch(armInstr->getOpcode()) {
        // Arithmetic
        case InstructionOpcode::ADD:
        case InstructionOpcode::SUB:
            return fail(EncodeError::InstructionNotImplemented);
        // Logical
        case InstructionOpcode::AND:
        case InstructionOpcode::ORR:
        case InstructionOpcode::EOR:
            return fail(EncodeError::InstructionNotImplemented);
        // Shift
        case InstructionOpcode::LSL:
        case InstructionOpcode::LSR:
        case InstructionOpcode::ASR:
            return fail(EncodeError::InstructionNotImplemented);
        // Data movement
        case InstructionOpcode::MOV:
        case InstructionOpcode::MOVZ:
        case InstructionOpcode::MOVK:
        case InstructionOpcode::MOVN:
            return fail(EncodeError::InstructionNotImplemented);
        // Comparison
        case InstructionOpcode::CMP:
        case InstructionOpcode::CMN:
        case InstructionOpcode::CSET:
            return fail(EncodeError::InstructionNotImplemented);
        // Load
        case InstructionOpcode::LDR:
        case InstructionOpcode::LDRB:
        case InstructionOpcode::LDRH:
        case InstructionOpcode::LDRSB:
        case InstructionOpcode::LDRSH:
            return fail(EncodeError::InstructionNotImplemented);
        // Store
        case InstructionOpcode::STR:
        case InstructionOpcode::STRB:
        case InstructionOpcode::STRH:
            return fail(EncodeError::InstructionNotImplemented);
        // Control flow
        case InstructionOpcode::B:
        case InstructionOpcode::B_COND:
        case InstructionOpcode::BR:
        case InstructionOpcode::BL:
        case InstructionOpcode::BLR:
        case InstructionOpcode::RET:
            return fail(EncodeError::InstructionNotImplemented);
        // Miscellaneous
        case InstructionOpcode::NOP:
        case InstructionOpcode::DMB:
            return fail(EncodeError::InstructionNotImplemented);
        default:
            return fail(EncodeError::UnsupportedInstruction);
    }
}

}
}