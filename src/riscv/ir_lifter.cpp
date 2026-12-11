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
            return liftSub(*rvInstr, builder);
        case InstructionOpcode::SLL:
            return liftSll(*rvInstr, builder);
        case InstructionOpcode::SLT:
            return liftSlt(*rvInstr, builder);
        case InstructionOpcode::SLTU:
            return liftSltu(*rvInstr, builder);
        case InstructionOpcode::XOR:
            return liftXor(*rvInstr, builder);
        case InstructionOpcode::SRL:
            return liftSrl(*rvInstr, builder);
        case InstructionOpcode::SRA:
            return liftSra(*rvInstr, builder);
        case InstructionOpcode::OR:
            return liftOr(*rvInstr, builder);
        case InstructionOpcode::AND:
            return liftAnd(*rvInstr, builder);
        // Register-immediate arithmetic (I-type)
        case InstructionOpcode::ADDI:
            return liftAddi(*rvInstr, builder);
        case InstructionOpcode::SLLI:
            return liftSlli(*rvInstr, builder);
        case InstructionOpcode::SLTI:
            return liftSlti(*rvInstr, builder);
        case InstructionOpcode::SLTIU:
            return liftSltiu(*rvInstr, builder);
        case InstructionOpcode::XORI:
            return liftXori(*rvInstr, builder);
        case InstructionOpcode::SRLI:
            return liftSrli(*rvInstr, builder);
        case InstructionOpcode::SRAI:
            return liftSrai(*rvInstr, builder);
        case InstructionOpcode::ORI:
            return liftOri(*rvInstr, builder);
        case InstructionOpcode::ANDI:
            return liftAndi(*rvInstr, builder);
        // Memory loads (I-type)
        case InstructionOpcode::LB:
            return liftLb(*rvInstr, builder);
        case InstructionOpcode::LH:
            return liftLh(*rvInstr, builder);
        case InstructionOpcode::LW:
            return liftLw(*rvInstr, builder);
        case InstructionOpcode::LBU:
            return liftLbu(*rvInstr, builder);
        case InstructionOpcode::LHU:
            return liftLhu(*rvInstr, builder);
        // Memory stores (S-type)
        case InstructionOpcode::SB:
            return liftSb(*rvInstr, builder);
        case InstructionOpcode::SH:
            return liftSh(*rvInstr, builder);
        case InstructionOpcode::SW:
            return liftSw(*rvInstr, builder);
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
        IRType::I32,
        builder
    );
    IROperand rhs = ReadRegister(
        reg2,
        IRType::I32,
        builder
    );

    IRValue dst = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::I32,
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
        IRType::I32,
        builder
    );

    IRImmediate rhs = builder.createImmediate(
        IRType::I32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IRValue dst = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::I32,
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
RV32IIRLifter::liftSub(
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
        IRType::I32,
        builder
    );
    IROperand rhs = ReadRegister(
        reg2,
        IRType::I32,
        builder
    );

    IRValue dst = builder.emitArithmetic(
        ArithmeticOp::SUB,
        IRType::I32,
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
RV32IIRLifter::liftAnd(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::LogicOp;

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
        IRType::I32,
        builder
    );
    IROperand rhs = ReadRegister(
        reg2,
        IRType::I32,
        builder
    );

    IRValue dst = builder.emitLogic(
        LogicOp::AND,
        IRType::I32,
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
RV32IIRLifter::liftOr(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::LogicOp;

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
        IRType::I32,
        builder
    );
    IROperand rhs = ReadRegister(
        reg2,
        IRType::I32,
        builder
    );

    IRValue dst = builder.emitLogic(
        LogicOp::OR,
        IRType::I32,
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
RV32IIRLifter::liftXor(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::LogicOp;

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
        IRType::I32,
        builder
    );
    IROperand rhs = ReadRegister(
        reg2,
        IRType::I32,
        builder
    );

    IRValue dst = builder.emitLogic(
        LogicOp::XOR,
        IRType::I32,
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
RV32IIRLifter::liftSll(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ShiftParameters;
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::LogicOp;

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

    IRImmediate rhs_mask = builder.createImmediate(
        IRType::U32,
        static_cast<uint32_t>(0x1F)
    );

    IROperand rhs_masked = builder.emitLogic(
        LogicOp::AND,
        IRType::U32,
        rhs_mask,
        rhs
    );

    ShiftParameters params = {
        .direction = ShiftDirection::LEFT,
        .type      = ShiftType::LOGICAL
    };

    IRValue dst = builder.emitShift(
        params,
        IRType::U32,
        lhs,
        rhs_masked
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftSrl(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ShiftParameters;
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::LogicOp;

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

    IRImmediate rhs_mask = builder.createImmediate(
        IRType::U32,
        static_cast<uint32_t>(0x1F)
    );

    IROperand rhs_masked = builder.emitLogic(
        LogicOp::AND,
        IRType::U32,
        rhs_mask,
        rhs
    );

    ShiftParameters params = {
        .direction = ShiftDirection::RIGHT,
        .type      = ShiftType::LOGICAL
    };

    IRValue dst = builder.emitShift(
        params,
        IRType::U32,
        lhs,
        rhs_masked
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftSra(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ShiftParameters;
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::LogicOp;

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
        IRType::I32,
        builder
    );

    IROperand rhs = ReadRegister(
        reg2,
        IRType::U32,
        builder
    );

    IRImmediate rhs_mask = builder.createImmediate(
        IRType::U32,
        static_cast<uint32_t>(0x1F)
    );

    IROperand rhs_masked = builder.emitLogic(
        LogicOp::AND,
        IRType::U32,
        rhs_mask,
        rhs
    );

    ShiftParameters params = {
        .direction = ShiftDirection::RIGHT,
        .type      = ShiftType::LOGICAL
    };

    IRValue dst = builder.emitShift(
        params,
        IRType::I32,
        lhs,
        rhs_masked
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftSlli(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ShiftParameters;
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::LogicOp;

    if (instruction.operands.rs1   == std::nullopt ||
        instruction.operands.shamt == std::nullopt ||
        instruction.operands.rd    == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    std::uint8_t shamt   = *instruction.operands.shamt;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    if (shamt > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand lhs = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );

    IROperand rhs = builder.createImmediate(
        IRType::U32,
        static_cast<uint32_t>(shamt)
    );

    ShiftParameters params = {
        .direction = ShiftDirection::LEFT,
        .type      = ShiftType::LOGICAL
    };

    IRValue dst = builder.emitShift(
        params,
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
RV32IIRLifter::liftSrli(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ShiftParameters;
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::LogicOp;

    if (instruction.operands.rs1   == std::nullopt ||
        instruction.operands.shamt == std::nullopt ||
        instruction.operands.rd    == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    std::uint8_t shamt   = *instruction.operands.shamt;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    if (shamt > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand lhs = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );

    IROperand rhs = builder.createImmediate(
        IRType::U32,
        static_cast<uint32_t>(shamt)
    );

    ShiftParameters params = {
        .direction = ShiftDirection::RIGHT,
        .type      = ShiftType::LOGICAL
    };

    IRValue dst = builder.emitShift(
        params,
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
RV32IIRLifter::liftSrai(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ShiftParameters;
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::LogicOp;

    if (instruction.operands.rs1   == std::nullopt ||
        instruction.operands.shamt == std::nullopt ||
        instruction.operands.rd    == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    std::uint8_t shamt   = *instruction.operands.shamt;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    if (shamt > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand lhs = ReadRegister(
        reg1,
        IRType::I32,
        builder
    );

    IROperand rhs = builder.createImmediate(
        IRType::U32,
        static_cast<uint32_t>(shamt)
    );

    ShiftParameters params = {
        .direction = ShiftDirection::RIGHT,
        .type      = ShiftType::ARITHMETIC
    };

    IRValue dst = builder.emitShift(
        params,
        IRType::I32,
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
RV32IIRLifter::liftAndi(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::LogicOp;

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
    IROperand rhs = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IRValue dst = builder.emitLogic(
        LogicOp::AND,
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
RV32IIRLifter::liftOri(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::LogicOp;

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
    IROperand rhs = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IRValue dst = builder.emitLogic(
        LogicOp::OR,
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
RV32IIRLifter::liftXori(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::LogicOp;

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
    IROperand rhs = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IRValue dst = builder.emitLogic(
        LogicOp::XOR,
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
RV32IIRLifter::liftSlt(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::CompareOp;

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
        IRType::I32,
        builder
    );
    IROperand rhs = ReadRegister(
        reg2,
        IRType::I32,
        builder
    );

    IRValue dst = builder.emitCompare(
        CompareOp::LESS,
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
RV32IIRLifter::liftSltu(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::CompareOp;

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

    IRValue dst = builder.emitCompare(
        CompareOp::LESS,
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
RV32IIRLifter::liftSlti(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::CompareOp;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    Immediate    imm     = *instruction.operands.imm;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand lhs = ReadRegister(
        reg1,
        IRType::I32,
        builder
    );
    IROperand rhs = builder.createImmediate(
        IRType::I32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IRValue dst = builder.emitCompare(
        CompareOp::LESS,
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
RV32IIRLifter::liftSltiu(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::CompareOp;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    Immediate    imm     = *instruction.operands.imm;
    std::uint8_t reg_dst = *instruction.operands.rd;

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
    IROperand rhs = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IRValue dst = builder.emitCompare(
        CompareOp::LESS,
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
RV32IIRLifter::liftLb(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::LoadExtension;
    using ir::LoadParameters;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    Immediate    imm     = *instruction.operands.imm;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand base_addr = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand offset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IROperand address = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        base_addr,
        offset
    );

    LoadParameters params = {
        .accessType = IRType::U8,
        .extension  = LoadExtension::SIGN
    };

    IRValue dst = builder.emitLoad(
        params,
        IRType::I32,
        address
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftLh(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::LoadExtension;
    using ir::LoadParameters;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    Immediate    imm     = *instruction.operands.imm;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand base_addr = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand offset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IROperand address = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        base_addr,
        offset
    );

    LoadParameters params = {
        .accessType = IRType::U16,
        .extension  = LoadExtension::SIGN
    };

    IRValue dst = builder.emitLoad(
        params,
        IRType::I32,
        address
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftLw(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::LoadExtension;
    using ir::LoadParameters;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    Immediate    imm     = *instruction.operands.imm;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand base_addr = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand offset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IROperand address = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        base_addr,
        offset
    );

    LoadParameters params = {
        .accessType = IRType::U32,
        .extension  = LoadExtension::NONE
    };

    IRValue dst = builder.emitLoad(
        params,
        IRType::U32,
        address
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftLbu(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::LoadExtension;
    using ir::LoadParameters;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    Immediate    imm     = *instruction.operands.imm;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand base_addr = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand offset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IROperand address = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        base_addr,
        offset
    );

    LoadParameters params = {
        .accessType = IRType::U8,
        .extension  = LoadExtension::ZERO
    };

    IRValue dst = builder.emitLoad(
        params,
        IRType::U32,
        address
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftLhu(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::LoadExtension;
    using ir::LoadParameters;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1    = *instruction.operands.rs1;
    Immediate    imm     = *instruction.operands.imm;
    std::uint8_t reg_dst = *instruction.operands.rd;

    if (reg1 > 31 || reg_dst > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand base_addr = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand offset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IROperand address = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        base_addr,
        offset
    );

    LoadParameters params = {
        .accessType = IRType::U16,
        .extension  = LoadExtension::ZERO
    };

    IRValue dst = builder.emitLoad(
        params,
        IRType::U32,
        address
    );

    WriteRegister(
        reg_dst,
        dst,
        builder
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftSb(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::StoreExtension;
    using ir::StoreParameters;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.rs2 == std::nullopt ||
        instruction.operands.imm == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1 = *instruction.operands.rs1;
    std::uint8_t reg2 = *instruction.operands.rs2;
    Immediate    imm  = *instruction.operands.imm;

    if (reg1 > 31 || reg2 > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand base_addr = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand offset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IROperand address = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        base_addr,
        offset
    );

    StoreParameters params = {
        .accessType = IRType::U8,
        .extension  = StoreExtension::NONE
    };

    IROperand value = ReadRegister(
        reg2,
        IRType::U32,
        builder
    );

    builder.emitStore(
        params,
        address,
        value
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftSh(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::StoreExtension;
    using ir::StoreParameters;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.rs2 == std::nullopt ||
        instruction.operands.imm == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1 = *instruction.operands.rs1;
    std::uint8_t reg2 = *instruction.operands.rs2;
    Immediate    imm  = *instruction.operands.imm;

    if (reg1 > 31 || reg2 > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand base_addr = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand offset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IROperand address = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        base_addr,
        offset
    );

    StoreParameters params = {
        .accessType = IRType::U16,
        .extension  = StoreExtension::NONE
    };

    IROperand value = ReadRegister(
        reg2,
        IRType::U32,
        builder
    );

    builder.emitStore(
        params,
        address,
        value
    );

    return {};
}

IRLiftResult
RV32IIRLifter::liftSw(
    const RV32IInstruction& instruction,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::StoreExtension;
    using ir::StoreParameters;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.rs2 == std::nullopt ||
        instruction.operands.imm == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t reg1 = *instruction.operands.rs1;
    std::uint8_t reg2 = *instruction.operands.rs2;
    Immediate    imm  = *instruction.operands.imm;

    if (reg1 > 31 || reg2 > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand base_addr = ReadRegister(
        reg1,
        IRType::U32,
        builder
    );
    IROperand offset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IROperand address = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        base_addr,
        offset
    );

    StoreParameters params = {
        .accessType = IRType::U32,
        .extension  = StoreExtension::NONE
    };

    IROperand value = ReadRegister(
        reg2,
        IRType::U32,
        builder
    );

    builder.emitStore(
        params,
        address,
        value
    );

    return {};
}

}
}