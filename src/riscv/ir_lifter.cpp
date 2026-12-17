#include "riscv/ir_lifter.hpp"

namespace xmyrarm {
namespace riscv {

IRLiftResult
RV32IM_ZbbIRLifter::lift(
    const Instruction&   instruction,
    const std::uint64_t& guestInstructionPC,
    IRBlockBuilder&      builder
) {
    if (builder.isTerminated()) {
        return std::unexpected(
            IRLiftError::BlockTerminated
        );
    }

    if (instruction.architecture() != Architecture::rv32im_zbb) {
        return std::unexpected(
            IRLiftError::ArchitectureMismatch
        );
    }

    const auto rvInstr =
        dynamic_cast<const GuestInstruction*>(&instruction);

    if (rvInstr == nullptr) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    using ir::ArithmeticOp;
    using ir::BitManipulationOp;
    using ir::LogicOp;

    switch(rvInstr->opcode) {
        // Register-register arithmetic (R-type)
        case InstructionOpcode::ADD:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::ADD);
        case InstructionOpcode::SUB:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::SUB);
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
        case InstructionOpcode::MUL:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::MUL);
        case InstructionOpcode::MULH:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::MUL_HIGH_SIGNED);
        case InstructionOpcode::MULHSU:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::MUL_HIGH_SIGNED_UNSIGNED);
        case InstructionOpcode::MULHU:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::MUL_HIGH_UNSIGNED);
        case InstructionOpcode::DIV:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::SDIV);
        case InstructionOpcode::DIVU:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::UDIV);
        case InstructionOpcode::REM:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::SREM);
        case InstructionOpcode::REMU:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::UREM);
        // Basic bit manipulation (Zbb extension)
        case InstructionOpcode::ANDN:
            return liftRegisterLogic(*rvInstr, builder, LogicOp::AND_NOT);
        case InstructionOpcode::ORN:
            return liftRegisterLogic(*rvInstr, builder, LogicOp::OR_NOT);
        case InstructionOpcode::XNOR:
            return liftRegisterLogic(*rvInstr, builder, LogicOp::XNOR);
        case InstructionOpcode::MIN:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::SMIN);
        case InstructionOpcode::MINU:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::UMIN);
        case InstructionOpcode::MAX:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::SMAX);
        case InstructionOpcode::MAXU:
            return liftRegisterArithmetic(*rvInstr, builder, ArithmeticOp::UMAX);
        case InstructionOpcode::ROL:
        case InstructionOpcode::ROR:
        case InstructionOpcode::RORI:
            return liftRotate(*rvInstr, builder);
        case InstructionOpcode::CLZ:
            return liftBitManipulation(*rvInstr, builder, BitManipulationOp::COUNT_LEADING_ZEROS);
        case InstructionOpcode::CTZ:
            return liftBitManipulation(*rvInstr, builder, BitManipulationOp::COUNT_TRAILING_ZEROS);
        case InstructionOpcode::CPOP:
            return liftBitManipulation(*rvInstr, builder, BitManipulationOp::POPULATION_COUNT);
        case InstructionOpcode::SEXT_B:
            return liftBitManipulation(*rvInstr, builder, BitManipulationOp::SIGN_EXTEND_BYTE);
        case InstructionOpcode::SEXT_H:
            return liftBitManipulation(*rvInstr, builder, BitManipulationOp::SIGN_EXTEND_HALFWORD);
        case InstructionOpcode::ZEXT_H:
            return liftBitManipulation(*rvInstr, builder, BitManipulationOp::ZERO_EXTEND_HALFWORD);
        case InstructionOpcode::ORC_B:
            return liftBitManipulation(*rvInstr, builder, BitManipulationOp::OR_COMBINE_BYTES);
        case InstructionOpcode::REV8:
            return liftBitManipulation(*rvInstr, builder, BitManipulationOp::REVERSE_BYTES);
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
            return liftBeq(*rvInstr, guestInstructionPC, builder);
        case InstructionOpcode::BNE:
            return liftBne(*rvInstr, guestInstructionPC, builder);
        case InstructionOpcode::BLT:
            return liftBlt(*rvInstr, guestInstructionPC, builder);
        case InstructionOpcode::BGE:
            return liftBge(*rvInstr, guestInstructionPC, builder);
        case InstructionOpcode::BLTU:
            return liftBltu(*rvInstr, guestInstructionPC, builder);
        case InstructionOpcode::BGEU:
            return liftBgeu(*rvInstr, guestInstructionPC, builder);
        // Upper immediate operations (U-type)
        case InstructionOpcode::LUI:
            return liftLui(*rvInstr, builder);
        case InstructionOpcode::AUIPC:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Unconditional jumps
        case InstructionOpcode::JAL:     // J-type
            return liftJal(*rvInstr, guestInstructionPC, builder);
        case InstructionOpcode::JALR:    // I-type
            return liftJalr(*rvInstr, guestInstructionPC, builder);
        // Memory ordering (I-type)
        case InstructionOpcode::FENCE:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // System instructions (I-type)
        case InstructionOpcode::ECALL:
            return liftEcall(*rvInstr, guestInstructionPC, builder);
        case InstructionOpcode::EBREAK:
            return std::unexpected(
                IRLiftError::InstructionNotImplemented
            );
        // Control Status Registers operation instructions (Zicsr extension)
        case InstructionOpcode::CSRRW:
            return liftCsrrw(*rvInstr, builder);
        case InstructionOpcode::CSRRS:
            return liftCsrrs(*rvInstr, builder);
        case InstructionOpcode::CSRRC:
            return liftCsrrc(*rvInstr, builder);
        case InstructionOpcode::CSRRWI:
            return liftCsrrwi(*rvInstr, builder);
        case InstructionOpcode::CSRRSI:
            return liftCsrrsi(*rvInstr, builder);
        case InstructionOpcode::CSRRCI:
            return liftCsrrci(*rvInstr, builder);
        default:
            return std::unexpected(
                IRLiftError::InvalidInstruction
            );
    }

}

namespace {

bool isGuestRegister(std::optional<std::uint8_t> reg) {
    return reg && *reg < 32;
}

}

IRLiftResult
RV32IM_ZbbIRLifter::liftRegisterLogic(
    const GuestInstruction& instruction,
    IRBlockBuilder& builder,
    ir::LogicOp operation
) {
    const auto& operands = instruction.operands;
    if (!isGuestRegister(operands.rd) || !isGuestRegister(operands.rs1) ||
        !isGuestRegister(operands.rs2)) {
        return std::unexpected(IRLiftError::InvalidInstruction);
    }

    const auto lhs = ReadRegister(*operands.rs1, IRType::I32, builder);
    const auto rhs = ReadRegister(*operands.rs2, IRType::I32, builder);
    WriteRegister(*operands.rd, builder.emitLogic(operation, IRType::I32, lhs, rhs), builder);
    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftRotate(const GuestInstruction& instruction, IRBlockBuilder& builder) {
    using ir::ShiftDirection;
    using ir::ShiftType;

    const auto& operands = instruction.operands;
    const bool immediate = instruction.opcode == InstructionOpcode::RORI;
    if (!isGuestRegister(operands.rd) || !isGuestRegister(operands.rs1) ||
        (immediate ? (!operands.shamt || *operands.shamt >= 32) :
                     !isGuestRegister(operands.rs2))) {
        return std::unexpected(IRLiftError::InvalidInstruction);
    }

    const auto value = ReadRegister(*operands.rs1, IRType::I32, builder);
    const IROperand amount = immediate
        ? IROperand{builder.createImmediate(IRType::I32, *operands.shamt)}
        : ReadRegister(*operands.rs2, IRType::I32, builder);
    const auto direction = instruction.opcode == InstructionOpcode::ROL
        ? ShiftDirection::LEFT : ShiftDirection::RIGHT;
    const auto result = builder.emitShift({direction, ShiftType::ROTATE},
                                          IRType::I32, value, amount);
    WriteRegister(*operands.rd, result, builder);
    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftBitManipulation(
    const GuestInstruction& instruction,
    IRBlockBuilder& builder,
    ir::BitManipulationOp operation
) {
    const auto& operands = instruction.operands;
    if (!isGuestRegister(operands.rd) || !isGuestRegister(operands.rs1)) {
        return std::unexpected(IRLiftError::InvalidInstruction);
    }

    const auto source = ReadRegister(*operands.rs1, IRType::I32, builder);
    const auto result = builder.emitBitManipulation(operation, IRType::I32, source);
    WriteRegister(*operands.rd, result, builder);
    return {};
}

IROperand
RV32IM_ZbbIRLifter::ReadRegister(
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
RV32IM_ZbbIRLifter::WriteRegister(
    const std::uint8_t& reg,
    const IRValue&      value,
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
RV32IM_ZbbIRLifter::liftRegisterArithmetic(
    const GuestInstruction& instruction,
    IRBlockBuilder&         builder,
    ir::ArithmeticOp        operation
) {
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
        operation,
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
RV32IM_ZbbIRLifter::liftAddi(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftAnd(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftOr(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftXor(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSll(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSrl(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSra(
    const GuestInstruction& instruction,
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
        .type      = ShiftType::ARITHMETIC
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
RV32IM_ZbbIRLifter::liftSlli(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSrli(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSrai(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftAndi(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftOri(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftXori(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSlt(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSltu(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSlti(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSltiu(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftLb(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftLh(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftLw(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftLbu(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftLhu(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSb(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSh(
    const GuestInstruction& instruction,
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
RV32IM_ZbbIRLifter::liftSw(
    const GuestInstruction& instruction,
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

IRLiftResult
RV32IM_ZbbIRLifter::liftBeq(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    using ir::BranchParameters;
    using ir::BranchConditionFunction;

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

    IROperand takenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + imm.i32)
    );

    IROperand notTakenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + 4)
    );

    BranchParameters params = {
        .condition      = BranchConditionFunction::EQUAL,
        .takenTarget    = takenTarget,
        .notTakenTarget = notTakenTarget,
    };

    builder.emitBranch(
        params,
        lhs,
        rhs
    );

    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftBne(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    using ir::BranchParameters;
    using ir::BranchConditionFunction;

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

    IROperand takenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + imm.i32)
    );

    IROperand notTakenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + 4)
    );

    BranchParameters params = {
        .condition      = BranchConditionFunction::NOTEQUAL,
        .takenTarget    = takenTarget,
        .notTakenTarget = notTakenTarget,
    };

    builder.emitBranch(
        params,
        lhs,
        rhs
    );

    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftBlt(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    using ir::BranchParameters;
    using ir::BranchConditionFunction;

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

    IROperand takenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + imm.i32)
    );

    IROperand notTakenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + 4)
    );

    BranchParameters params = {
        .condition      = BranchConditionFunction::LESS,
        .takenTarget    = takenTarget,
        .notTakenTarget = notTakenTarget,
    };

    builder.emitBranch(
        params,
        lhs,
        rhs
    );

    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftBge(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    using ir::BranchParameters;
    using ir::BranchConditionFunction;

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

    IROperand takenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + imm.i32)
    );

    IROperand notTakenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + 4)
    );

    BranchParameters params = {
        .condition      = BranchConditionFunction::GREATEREQUAL,
        .takenTarget    = takenTarget,
        .notTakenTarget = notTakenTarget,
    };

    builder.emitBranch(
        params,
        lhs,
        rhs
    );

    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftBltu(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    using ir::BranchParameters;
    using ir::BranchConditionFunction;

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

    IROperand takenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + imm.i32)
    );

    IROperand notTakenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + 4)
    );

    BranchParameters params = {
        .condition      = BranchConditionFunction::LESS,
        .takenTarget    = takenTarget,
        .notTakenTarget = notTakenTarget,
    };

    builder.emitBranch(
        params,
        lhs,
        rhs
    );

    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftBgeu(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    using ir::BranchParameters;
    using ir::BranchConditionFunction;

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

    IROperand takenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + imm.i32)
    );

    IROperand notTakenTarget = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + 4)
    );

    BranchParameters params = {
        .condition      = BranchConditionFunction::GREATEREQUAL,
        .takenTarget    = takenTarget,
        .notTakenTarget = notTakenTarget,
    };

    builder.emitBranch(
        params,
        lhs,
        rhs
    );

    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftLui(
    const GuestInstruction& instruction,
    IRBlockBuilder&         builder
) {
    const auto& operands = instruction.operands;
    if (!operands.imm || !operands.rd || *operands.rd > 31) {
        return std::unexpected(IRLiftError::InvalidInstruction);
    }

    if (*operands.rd == 0) {
        return {};
    }

    const auto value = builder.createImmediate(IRType::U32, operands.imm->u32);
    WriteRegister(*operands.rd, builder.emitLoadImmediate(value), builder);
    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftEcall(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    const auto instructionPC = static_cast<std::uint32_t>(guestInstructionPC);
    const auto resumePC = static_cast<std::uint32_t>(guestInstructionPC + instruction.size());
    builder.emitEnvironmentCall(
        builder.createImmediate(IRType::U32, instructionPC),
        builder.createImmediate(IRType::U32, resumePC)
    );
    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftJal(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;

    if (instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    Immediate    imm = *instruction.operands.imm;
    std::uint8_t rd  = *instruction.operands.rd;

    if (rd > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IRImmediate jumpAddr = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(guestInstructionPC + imm.i32)
    );

    const IRValue link = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        builder.createImmediate(IRType::U32, 0),
        builder.createImmediate(IRType::U32, static_cast<std::uint32_t>(guestInstructionPC + 4))
    );

    builder.emitJump(
        jumpAddr,
        ir::IRJumpLink{
            .destination = {rd, IRType::U32},
            .returnAddress = link
        }
    );

    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftJalr(
    const GuestInstruction& instruction,
    const std::uint64_t&    guestInstructionPC,
    IRBlockBuilder&         builder
) {
    using ir::ArithmeticOp;
    using ir::LogicOp;

    if (instruction.operands.rs1 == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint8_t rs1 = *instruction.operands.rs1;
    Immediate    imm = *instruction.operands.imm;
    std::uint8_t rd  = *instruction.operands.rd;

    if (rs1 > 31 || rd > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    IROperand src = ReadRegister(
        rs1,
        IRType::U32,
        builder
    );

    IRImmediate jumpOffset = builder.createImmediate(
        IRType::U32,
        static_cast<std::uint32_t>(imm.i32)
    );

    IRValue jumpAddrNotMasked = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        src,
        jumpOffset
    );

    IRImmediate jumpMask = builder.createImmediate(
        IRType::U32,
        0xFFFFFFFE
    );

    IRValue jumpAddr = builder.emitLogic(
        LogicOp::AND,
        IRType::U32,
        jumpAddrNotMasked,
        jumpMask
    );

    const IRValue link = builder.emitArithmetic(
        ArithmeticOp::ADD,
        IRType::U32,
        builder.createImmediate(IRType::U32, 0),
        builder.createImmediate(IRType::U32, static_cast<std::uint32_t>(guestInstructionPC + 4))
    );

    builder.emitJump(
        jumpAddr,
        ir::IRJumpLink{
            .destination = {rd, IRType::U32},
            .returnAddress = link
        }
    );

    return {};
}

IRLiftResult
RV32IM_ZbbIRLifter::liftCsrrw(
    const GuestInstruction& instruction,
    IRBlockBuilder&         builder
) {
    if (instruction.operands.csr == std::nullopt ||
        instruction.operands.rs1 == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint16_t csr = *instruction.operands.csr;
    std::uint8_t  rs1 = *instruction.operands.rs1;
    std::uint8_t  rd  = *instruction.operands.rd;

    if (csr >= 0x1000 || rs1 > 31 || rd > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint32_t csrAddr = static_cast<std::uint32_t>(
        csr & 0xFFF
    );

    IRGuestCsr csrReg = IRGuestCsr{
        .address = csrAddr,
        .type    = IRType::U32
    };

    IROperand newCsrValue = ReadRegister(
        rs1,
        IRType::U32,
        builder
    );

    if (rd != 0) {
        IRValue value = builder.emitCsrSwap(
            csrReg,
            newCsrValue
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    else {
        builder.emitCsrWrite(
            csrReg,
            newCsrValue
        );

        return {};
    }
    std::unreachable();
}

IRLiftResult
RV32IM_ZbbIRLifter::liftCsrrs(
    const GuestInstruction& instruction,
    IRBlockBuilder&         builder
) {
    if (instruction.operands.csr == std::nullopt ||
        instruction.operands.rs1 == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint16_t csr = *instruction.operands.csr;
    std::uint8_t  rs1 = *instruction.operands.rs1;
    std::uint8_t  rd  = *instruction.operands.rd;

    if (csr >= 0x1000 || rs1 > 31 || rd > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint32_t csrAddr = static_cast<std::uint32_t>(
        csr & 0xFFF
    );

    IRGuestCsr csrReg = IRGuestCsr{
        .address = csrAddr,
        .type    = IRType::U32
    };

    IROperand mask = ReadRegister(
        rs1,
        IRType::U32,
        builder
    );

    if (rs1 != 0) {
        IRValue value = builder.emitCsrSetBits(
            csrReg,
            mask
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    else {
        IRValue value = builder.emitCsrRead(
            csrReg
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    std::unreachable();
}

IRLiftResult
RV32IM_ZbbIRLifter::liftCsrrc(
    const GuestInstruction& instruction,
    IRBlockBuilder&         builder
) {
    if (instruction.operands.csr == std::nullopt ||
        instruction.operands.rs1 == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint16_t csr = *instruction.operands.csr;
    std::uint8_t  rs1 = *instruction.operands.rs1;
    std::uint8_t  rd  = *instruction.operands.rd;

    if (csr >= 0x1000 || rs1 > 31 || rd > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint32_t csrAddr = static_cast<std::uint32_t>(
        csr & 0xFFF
    );

    IRGuestCsr csrReg = IRGuestCsr{
        .address = csrAddr,
        .type    = IRType::U32
    };

    IROperand mask = ReadRegister(
        rs1,
        IRType::U32,
        builder
    );

    if (rs1 != 0) {
        IRValue value = builder.emitCsrClearBits(
            csrReg,
            mask
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    else {
        IRValue value = builder.emitCsrRead(
            csrReg
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    std::unreachable();
}

IRLiftResult
RV32IM_ZbbIRLifter::liftCsrrwi(
    const GuestInstruction& instruction,
    IRBlockBuilder&         builder
) {
    if (instruction.operands.csr == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint16_t csr = *instruction.operands.csr;
    Immediate     imm = *instruction.operands.imm;
    std::uint8_t  rd  = *instruction.operands.rd;

    if (csr >= 0x1000 || imm.u32 > 31 || rd > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint32_t csrAddr = static_cast<std::uint32_t>(
        csr & 0xFFF
    );

    IRGuestCsr csrReg = IRGuestCsr{
        .address = csrAddr,
        .type    = IRType::U32
    };

    IROperand newCsrValue = builder.createImmediate(
        IRType::U32,
        imm.u32
    );

    if (rd != 0) {
        IRValue value = builder.emitCsrSwap(
            csrReg,
            newCsrValue
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    else {
        builder.emitCsrWrite(
            csrReg,
            newCsrValue
        );

        return {};
    }
    std::unreachable();
}

IRLiftResult
RV32IM_ZbbIRLifter::liftCsrrsi(
    const GuestInstruction& instruction,
    IRBlockBuilder&         builder
) {
    if (instruction.operands.csr == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint16_t csr = *instruction.operands.csr;
    Immediate     imm = *instruction.operands.imm;
    std::uint8_t  rd  = *instruction.operands.rd;

    if (csr >= 0x1000 || imm.u32 > 31 || rd > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint32_t csrAddr = static_cast<std::uint32_t>(
        csr & 0xFFF
    );

    IRGuestCsr csrReg = IRGuestCsr{
        .address = csrAddr,
        .type    = IRType::U32
    };

    IROperand mask = builder.createImmediate(
        IRType::U32,
        imm.u32
    );

    if (imm.u32 != 0) {
        IRValue value = builder.emitCsrSetBits(
            csrReg,
            mask
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    else {
        IRValue value = builder.emitCsrRead(
            csrReg
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    std::unreachable();
}

IRLiftResult
RV32IM_ZbbIRLifter::liftCsrrci(
    const GuestInstruction& instruction,
    IRBlockBuilder&         builder
) {
    if (instruction.operands.csr == std::nullopt ||
        instruction.operands.imm == std::nullopt ||
        instruction.operands.rd  == std::nullopt) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint16_t csr = *instruction.operands.csr;
    Immediate     imm = *instruction.operands.imm;
    std::uint8_t  rd  = *instruction.operands.rd;

    if (csr >= 0x1000 || imm.u32 > 31 || rd > 31) {
        return std::unexpected(
            IRLiftError::InvalidInstruction
        );
    }

    std::uint32_t csrAddr = static_cast<std::uint32_t>(
        csr & 0xFFF
    );

    IRGuestCsr csrReg = IRGuestCsr{
        .address = csrAddr,
        .type    = IRType::U32
    };

    IROperand mask = builder.createImmediate(
        IRType::U32,
        imm.u32
    );

    if (imm.u32 != 0) {
        IRValue value = builder.emitCsrClearBits(
            csrReg,
            mask
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    else {
        IRValue value = builder.emitCsrRead(
            csrReg
        );

        WriteRegister(
            rd,
            value,
            builder
        );

        return {};
    }
    std::unreachable();
}

}
}
