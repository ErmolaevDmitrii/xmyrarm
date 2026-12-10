#include "riscv/ir_lifter.hpp"

namespace xmyrarm {
namespace riscv {

IRLiftResult
RV32IIRLifter::lift(
    const Instruction&   instruction,
    const std::uint64_t& guestInstructionPC,
    IRBlockBuilder&      builder
) {
    if (builder.isTerminated()) {
        return std::unexpected(
            IRLiftError::BlockTerminated
        );
    }

    if (instruction.architecture() != Architecture::rv32i) {
        return std::unexpected(
            IRLiftError::ArchitectureMismatch
        );
    }

    const auto rvInstr =
        dynamic_cast<const RV32IInstruction*>(&instruction);

    if (rvInstr == nullptr) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    switch(rvInstr->opcode) {
        // Register-register arithmetic (R-type)
        case InstructionOpcode::ADD:
            return liftAdd(*rvInstr, builder);
        case InstructionOpcode::SUB:
        case InstructionOpcode::SLL:
        case InstructionOpcode::SLT:
        case InstructionOpcode::SLTU:
        case InstructionOpcode::XOR:
        case InstructionOpcode::SRL:
        case InstructionOpcode::SRA:
        case InstructionOpcode::OR:
        case InstructionOpcode::AND:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Register-immediate arithmetic (I-type)
        case InstructionOpcode::ADDI:
            return liftAddi(*rvInstr, builder);
        case InstructionOpcode::SLLI:
        case InstructionOpcode::SLTI:
        case InstructionOpcode::SLTIU:
        case InstructionOpcode::XORI:
        case InstructionOpcode::SRLI:
        case InstructionOpcode::SRAI:
        case InstructionOpcode::ORI:
        case InstructionOpcode::ANDI:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Memory loads (I-type)
        case InstructionOpcode::LB:
        case InstructionOpcode::LH:
        case InstructionOpcode::LW:
        case InstructionOpcode::LBU:
        case InstructionOpcode::LHU:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Memory stores (S-type)
        case InstructionOpcode::SB:
        case InstructionOpcode::SH:
        case InstructionOpcode::SW:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Conditional branches (B-type)
        case InstructionOpcode::BEQ:
        case InstructionOpcode::BNE:
        case InstructionOpcode::BLT:
        case InstructionOpcode::BGE:
        case InstructionOpcode::BLTU:
        case InstructionOpcode::BGEU:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Upper immediate operations (U-type)
        case InstructionOpcode::LUI:
        case InstructionOpcode::AUIPC:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Unconditional jumps
        case InstructionOpcode::JAL:     // J-type
        case InstructionOpcode::JALR:    // I-type
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Memory ordering (I-type)
        case InstructionOpcode::FENCE:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // System instructions (I-type)
        case InstructionOpcode::ECALL:
        case InstructionOpcode::EBREAK:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        default:
            return std::unexpected(
                IRLiftError::InvalidInstruction
            );
    }

}

IROperand
RV32IIRLifter::ReadRegister(
    const std::uint8_t& reg,
    const IRType&       type,
    IRBlockBuilder&     builder
) {
    if (reg == 0) {
        return builder.createImmediate(
            type,
            0
        );
    }

    return builder.emitReadRegister(
        type,
        reg
    );
}

void
RV32IIRLifter::WriteRegister(
    const std::uint8_t& reg,
    const IRValue&    value,
    IRBlockBuilder&     builder
) {
    if (reg == 0) {
        return;
    }

    builder.emitWriteRegister(
        value,
        reg
    );
}

IRLiftResult
RV32IIRLifter::liftAdd(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.rs2 == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    std::uint8_t reg2    = *instruction.operands.rs2;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg2 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand lhs = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand rhs = ReadRegister(
        reg2,
        IRType::U32,
        builder
    );

    IRValue dst = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        lhs,
        rhs
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftAddi(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t  reg1    = *instruction.operands.rs1;
    Immediate     imm     = *instruction.operands.imm;
    std::uint8_t  reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand lhs = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );

    IRImmediate rhs = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IRValue dst = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        lhs,
        rhs
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

}
}