#ifndef ARM64_INSTRUCTION_INSTRUCTION_OPERAND_LAYOUTS_HPP
#define ARM64_INSTRUCTION_INSTRUCTION_OPERAND_LAYOUTS_HPP

#include <cstdint>
#include <span>
#include <array>
#include <algorithm>

#include "instruction_operand.hpp"
#include "instruction_opcode.hpp"

namespace xmyrarm {
namespace arm64 {

enum class OperandLayout : std::uint8_t {
    NONE,

    // Single operand
    REG,
    IMM,
    GUEST_TARGET,
    GUEST_SYSCALL,

    // Two operands
    REG_REG,
    REG_IMM,
    REG_MEM,
    REG_GUEST_MEM,
    REG_GUEST_REG,
    REG_COND,
    COND_IMM,
    COND_GUEST_TARGET,
    REG_SHIFTED_REG,
    REG_EXTENDED_REG,

    // Three operands
    REG_REG_REG,
    REG_REG_IMM,
    REG_IMM_IMM,
    REG_REG_SHIFTED_REG,
    REG_REG_EXTENDED_REG,

    // Four operands
    REG_REG_REG_REG,
    REG_REG_REG_COND,

    INVALID
};

template<typename... Types>
bool matchesLayout(
    std::span<const Operand> operands
) noexcept {
    if (operands.size() != sizeof...(Types)) {
        return false;
    }

    std::size_t index = 0;

    return (
        std::holds_alternative<Types>(operands[index++])
        && ...
    );
};

inline OperandLayout getOperandLayout(
    std::span<const Operand> operands
) noexcept {
    using Reg = RegisterOperand;
    using Imm = ImmediateOperand;
    using Mem = MemoryOperand;
    using GuestMem = GuestMemoryOperand;
    using GuestReg = GuestRegisterOperand;
    using GuestTarget = GuestBranchTargetOperand;
    using ShR = ShiftedRegisterOperand;
    using ExR = ExtendedRegisterOperand;
    using Cond = ConditionOperand;

    if (operands.empty())
        return OperandLayout::NONE;

    if (matchesLayout<Reg>(operands))
        return OperandLayout::REG;

    if (matchesLayout<Imm>(operands))
        return OperandLayout::IMM;

    if (matchesLayout<GuestTarget>(operands))
        return OperandLayout::GUEST_TARGET;

    if (matchesLayout<GuestSyscallOperand>(operands))
        return OperandLayout::GUEST_SYSCALL;

    if (matchesLayout<Reg, Reg>(operands))
        return OperandLayout::REG_REG;

    if (matchesLayout<Reg, Imm>(operands))
        return OperandLayout::REG_IMM;

    if (matchesLayout<Reg, Mem>(operands))
        return OperandLayout::REG_MEM;

    if (matchesLayout<Reg, GuestMem>(operands))
        return OperandLayout::REG_GUEST_MEM;

    if (matchesLayout<Reg, GuestReg>(operands))
        return OperandLayout::REG_GUEST_REG;

    if (matchesLayout<Reg, Cond>(operands))
        return OperandLayout::REG_COND;

    if (matchesLayout<Cond, Imm>(operands))
        return OperandLayout::COND_IMM;

    if (matchesLayout<Cond, GuestTarget>(operands))
        return OperandLayout::COND_GUEST_TARGET;

    if (matchesLayout<Reg, ShR>(operands))
        return OperandLayout::REG_SHIFTED_REG;

    if (matchesLayout<Reg, ExR>(operands))
        return OperandLayout::REG_EXTENDED_REG;

    if (matchesLayout<Reg, Reg, Reg>(operands))
        return OperandLayout::REG_REG_REG;

    if (matchesLayout<Reg, Reg, Imm>(operands))
        return OperandLayout::REG_REG_IMM;

    if (matchesLayout<Reg, Imm, Imm>(operands))
        return OperandLayout::REG_IMM_IMM;

    if (matchesLayout<Reg, Reg, ShR>(operands))
        return OperandLayout::REG_REG_SHIFTED_REG;

    if (matchesLayout<Reg, Reg, ExR>(operands))
        return OperandLayout::REG_REG_EXTENDED_REG;

    if (matchesLayout<Reg, Reg, Reg, Reg>(operands))
        return OperandLayout::REG_REG_REG_REG;

    if (matchesLayout<Reg, Reg, Reg, Cond>(operands))
        return OperandLayout::REG_REG_REG_COND;

    return OperandLayout::INVALID;
}

namespace layouts {

using L = OperandLayout;

// Arithmetic
inline constexpr std::array arithmetic {
    L::REG_REG_REG,
    L::REG_REG_IMM,
    L::REG_REG_SHIFTED_REG,
    L::REG_REG_EXTENDED_REG
};

inline constexpr std::array multiplyDivide { L::REG_REG_REG };
inline constexpr std::array multiplySubtract { L::REG_REG_REG_REG };

// Logical
inline constexpr std::array logical {
    L::REG_REG_REG,
    L::REG_REG_IMM,
    L::REG_REG_SHIFTED_REG
};

inline constexpr std::array logicalInverted { L::REG_REG_REG, L::REG_REG_SHIFTED_REG };
inline constexpr std::array unaryRegister { L::REG_REG };
inline constexpr std::array rotateVariable { L::REG_REG_REG };
inline constexpr std::array conditionalSelect { L::REG_REG_REG_COND };

// Shift
inline constexpr std::array shift {
    L::REG_REG_REG,
    L::REG_REG_IMM
};

// Move
inline constexpr std::array move {
    L::REG_REG,
    L::REG_IMM
};

// Wide immediate move
inline constexpr std::array moveWide {
    L::REG_IMM,
    L::REG_IMM_IMM
};

// Comparison
inline constexpr std::array compare {
    L::REG_REG,
    L::REG_IMM,
    L::REG_SHIFTED_REG,
    L::REG_EXTENDED_REG
};

// Conditional set
inline constexpr std::array conditionalSet {
    L::REG_COND
};

// Load
inline constexpr std::array load {
    L::REG_MEM,
    L::REG_IMM,
    L::REG_GUEST_MEM,
    L::REG_GUEST_REG
};

inline constexpr std::array store {
    L::REG_MEM,
    L::REG_GUEST_MEM,
    L::REG_GUEST_REG
};

// Memory access
inline constexpr std::array memory {
    L::REG_MEM,
    L::REG_GUEST_MEM
};

// Immediate-only instructions
inline constexpr std::array immediate {
    L::IMM
};

inline constexpr std::array directBranch {
    L::IMM,
    L::GUEST_TARGET
};

// Conditional branch
inline constexpr std::array conditionalBranch {
    L::COND_IMM,
    L::COND_GUEST_TARGET
};

inline constexpr std::array branchRegister {
    L::REG,
    L::GUEST_TARGET
};

inline constexpr std::array indirectBranch {
    L::REG
};

// Return
inline constexpr std::array ret {
    L::NONE,
    L::REG,
    L::GUEST_SYSCALL
};

// No operands
inline constexpr std::array none {
    L::NONE
};

}

[[nodiscard]]
constexpr std::span<const OperandLayout>
getSupportedLayouts(InstructionOpcode opcode) noexcept {
    using O = InstructionOpcode;

    switch (opcode) {
        case O::ADD:
        case O::SUB:
            return layouts::arithmetic;
        case O::MUL:
        case O::SMULL:
        case O::UMULL:
        case O::SDIV:
        case O::UDIV:
            return layouts::multiplyDivide;
        case O::MSUB:
            return layouts::multiplySubtract;
        case O::AND:
        case O::ORR:
        case O::EOR:
            return layouts::logical;
        case O::BIC:
        case O::ORN:
        case O::EON:
            return layouts::logicalInverted;
        case O::CLZ:
        case O::RBIT:
        case O::REV:
            return layouts::unaryRegister;
        case O::LSL:
        case O::LSR:
        case O::ASR:
            return layouts::shift;
        case O::RORV:
            return layouts::rotateVariable;
        case O::MOV:
            return layouts::move;
        case O::MOVZ:
        case O::MOVK:
        case O::MOVN:
            return layouts::moveWide;
        case O::CMP:
        case O::CMN:
            return layouts::compare;
        case O::CSET:
            return layouts::conditionalSet;
        case O::CSEL:
            return layouts::conditionalSelect;
        case O::LDR:
            return layouts::load;
        case O::LDRB:
        case O::LDRH:
        case O::LDRSB:
        case O::LDRSH:
        case O::STRB:
        case O::STRH:
            return layouts::memory;
        case O::STR:
            return layouts::store;
        case O::B:
            return layouts::directBranch;
        case O::BL:
        case O::DMB:
            return layouts::immediate;
        case O::B_COND:
            return layouts::conditionalBranch;
        case O::BR:
            return layouts::branchRegister;
        case O::BLR:
            return layouts::indirectBranch;
        case O::RET:
            return layouts::ret;
        case O::NOP:
            return layouts::none;
    }

    return {};
}

[[nodiscard]]
constexpr bool isLayoutSupported(
    InstructionOpcode opcode,
    OperandLayout     layout
) noexcept {
    return std::ranges::contains(
        getSupportedLayouts(opcode),
        layout
    );
}

}
}

#endif
