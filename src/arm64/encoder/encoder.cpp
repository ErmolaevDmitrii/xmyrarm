#include "arm64/encoder/encoder.hpp"

#include <utility>

namespace xmyrarm {
namespace arm64 {

using EncodingWord = ARM64Encoder::EncodingWord;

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

    if (const auto validation = armInstr->validateInstruction(); !validation) {
        switch (validation.error()) {
            case ValidationError::UnsupportedOpcode:
                return fail(EncodeError::UnsupportedOpcode);
            case ValidationError::InvalidOperandLayout:
                return fail(EncodeError::InvalidOperandLayout);
            case ValidationError::InvalidImmediate:
                return fail(EncodeError::InvalidImmediate);
            default:
                return fail(EncodeError::InvalidOperands);
        }
    }

    const auto layout = armInstr->getLayout();
    if (layout == OperandLayout::REG_GUEST_MEM ||
        layout == OperandLayout::REG_GUEST_REG ||
        layout == OperandLayout::GUEST_TARGET  ||
        layout == OperandLayout::COND_GUEST_TARGET ||
        layout == OperandLayout::GUEST_SYSCALL) {
        return fail(EncodeError::InvalidOperands);
    }

    switch(armInstr->getOpcode()) {
        // Arithmetic
        case InstructionOpcode::ADD:
        case InstructionOpcode::SUB:
            return encodeArithmetics(*armInstr);
        case InstructionOpcode::MUL:
        case InstructionOpcode::SMULL:
        case InstructionOpcode::UMULL:
        case InstructionOpcode::SDIV:
        case InstructionOpcode::UDIV:
        case InstructionOpcode::MSUB:
            return encodeMultiplyDivide(*armInstr);
        // Logical
        case InstructionOpcode::AND:
        case InstructionOpcode::ORR:
        case InstructionOpcode::EOR:
        case InstructionOpcode::BIC:
        case InstructionOpcode::ORN:
        case InstructionOpcode::EON:
            return encodeLogical(*armInstr);
        // Shift
        case InstructionOpcode::LSL:
        case InstructionOpcode::LSR:
        case InstructionOpcode::ASR:
        case InstructionOpcode::RORV:
            return encodeShift(*armInstr);
        case InstructionOpcode::CLZ:
        case InstructionOpcode::RBIT:
        case InstructionOpcode::REV:
            return encodeUnaryRegister(*armInstr);
        // Data movement
        case InstructionOpcode::MOV:
            return encodeMove(*armInstr);
        case InstructionOpcode::MOVZ:
        case InstructionOpcode::MOVK:
        case InstructionOpcode::MOVN:
            return encodeMoveWide(*armInstr);
        // Comparison
        case InstructionOpcode::CMP:
        case InstructionOpcode::CMN:
            return encodeCompare(*armInstr);
        case InstructionOpcode::CSET:
            return encodeConditionalSet(*armInstr);
        case InstructionOpcode::CSEL:
            return encodeConditionalSelect(*armInstr);
        // Load
        case InstructionOpcode::LDR:
        case InstructionOpcode::LDRB:
        case InstructionOpcode::LDRH:
        case InstructionOpcode::LDRSB:
        case InstructionOpcode::LDRSH:
        // Store
        case InstructionOpcode::STR:
        case InstructionOpcode::STRB:
        case InstructionOpcode::STRH:
            return encodeMemory(*armInstr);
        // Control flow
        case InstructionOpcode::B:
        case InstructionOpcode::B_COND:
        case InstructionOpcode::BR:
        case InstructionOpcode::BL:
        case InstructionOpcode::BLR:
        case InstructionOpcode::RET:
            return encodeBranch(*armInstr);
        // Miscellaneous
        case InstructionOpcode::NOP:
        case InstructionOpcode::DMB:
            return encodeSystem(*armInstr);
        default:
            return fail(EncodeError::UnsupportedInstruction);
    }
    std::unreachable();
}

EncodeResult
ARM64Encoder::encodeMultiplyDivide(const ARM64Instruction& instruction) const {
    using O = InstructionOpcode;
    const auto operands = instruction.getOperands();
    const auto rd = getRegisterID(std::get<RegisterOperand>(operands[0]));
    const auto rn = getRegisterID(std::get<RegisterOperand>(operands[1]));
    const auto rm = getRegisterID(std::get<RegisterOperand>(operands[2]));
    if (!rd || !rn || !rm) {
        return fail(EncodeError::InvalidOperands);
    }

    MultiplyDivideLayout layout{.fixedBits = 0, .rm = *rm, .ra = 0, .rn = *rn, .rd = *rd};
    switch (instruction.getOpcode()) {
        case O::MUL:
            layout.fixedBits = 0x1b000000;
            layout.ra = 31;
            break;
        case O::SMULL:
            layout.fixedBits = 0x9b200000;
            layout.ra = 31;
            break;
        case O::UMULL:
            layout.fixedBits = 0x9ba00000;
            layout.ra = 31;
            break;
        case O::SDIV:
            layout.fixedBits = 0x1ac00c00;
            break;
        case O::UDIV:
            layout.fixedBits = 0x1ac00800;
            break;
        case O::MSUB: {
            const auto ra = getRegisterID(std::get<RegisterOperand>(operands[3]));
            if (!ra) {
                return fail(EncodeError::InvalidOperands);
            }
            layout.fixedBits = 0x1b008000;
            layout.ra = *ra;
            break;
        }
        default:
            return fail(EncodeError::UnsupportedOpcode);
    }
    return wordToBytes(layout.encode());
}

EncodeResult
ARM64Encoder::encodeArithmetics(
    const ARM64Instruction& instruction
) const {
    const auto opcode    = instruction.getOpcode();
    const auto layout    = instruction.getLayout();
    const auto& operands = instruction.getOperands();

    const auto& rd = std::get<RegisterOperand>(operands[0]);
    const auto& rn = std::get<RegisterOperand>(operands[1]);

    const bool sf = rd.width == RegisterWidth::X;
    const bool op = opcode == InstructionOpcode::SUB;

    const auto rdEncoded = getRegisterID(rd);
    const auto rnEncoded = getRegisterID(rn);

    if (!rdEncoded || !rnEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    switch (layout) {
        case OperandLayout::REG_REG_IMM: {
            const auto& imm =
                std::get<ImmediateOperand>(operands[2]);

            const bool sh = imm.value > 0xFFF;

            return wordToBytes(
                AddSubImmediateLayout {
                    .sf    = sf,
                    .s     = false,
                    .op    = op,
                    .sh    = sh,
                    .imm12 = static_cast<std::uint16_t>(
                        sh ? imm.value >> 12 : imm.value
                    ),
                    .rn    = *rnEncoded,
                    .rd    = *rdEncoded
                }.encode()
            );
        }

        case OperandLayout::REG_REG_REG: {
            const auto& rm =
                std::get<RegisterOperand>(operands[2]);

            const auto rmEncoded = getRegisterID(rm);
            if (!rmEncoded) {
                return fail(EncodeError::InvalidOperands);
            }

            return wordToBytes(
                AddSubShiftedRegisterLayout {
                    .sf    = sf,
                    .op    = op,
                    .s     = false,
                    .shift = 0,
                    .rm    = *rmEncoded,
                    .imm6  = 0,
                    .rn    = *rnEncoded,
                    .rd    = *rdEncoded
                }.encode()
            );
        }

        case OperandLayout::REG_REG_SHIFTED_REG: {
            const auto& rm =
                std::get<ShiftedRegisterOperand>(operands[2]);

            const auto rmEncoded = getRegisterID(rm.reg);
            if (!rmEncoded) {
                return fail(EncodeError::InvalidOperands);
            }

            return wordToBytes(
                AddSubShiftedRegisterLayout {
                    .sf    = sf,
                    .op    = op,
                    .s     = false,
                    .shift = static_cast<uint8_t>(rm.shiftType),
                    .rm    = *rmEncoded,
                    .imm6  = static_cast<std::uint8_t>(rm.shamt),
                    .rn    = *rnEncoded,
                    .rd    = *rdEncoded
                }.encode()
            );
        }

        case OperandLayout::REG_REG_EXTENDED_REG: {
            const auto& rm =
                std::get<ExtendedRegisterOperand>(operands[2]);

            const auto rmEncoded = getRegisterID(rm.reg);
            if (!rmEncoded) {
                return fail(EncodeError::InvalidOperands);
            }

            return wordToBytes(
                AddSubExtendedRegisterLayout {
                    .sf     = sf,
                    .s      = false,
                    .op     = op,
                    .rm     = *rmEncoded,
                    .option = static_cast<std::uint8_t>(rm.extendType),
                    .imm3   = static_cast<std::uint8_t>(rm.shamt),
                    .rn     = *rnEncoded,
                    .rd     = *rdEncoded
                }.encode()
            );
        }

        default:
            return fail(EncodeError::InvalidOperandLayout);
    }
    std::unreachable();
}

[[nodiscard]]
EncodeResult
ARM64Encoder::encodeLogical(
    const ARM64Instruction& instruction
) const {
    const auto opcode    = instruction.getOpcode();
    const auto layout    = instruction.getLayout();
    const auto& operands = instruction.getOperands();

    const auto& rd = std::get<RegisterOperand>(operands[0]);
    const auto& rn = std::get<RegisterOperand>(operands[1]);

    const bool sf = (rd.width == RegisterWidth::X);

    const auto rdEncoded = getRegisterID(rd);
    const auto rnEncoded = getRegisterID(rn);

    if (!rdEncoded || !rnEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    std::uint8_t ops {};
    const bool invert = opcode == InstructionOpcode::BIC ||
                        opcode == InstructionOpcode::ORN ||
                        opcode == InstructionOpcode::EON;

    switch (opcode) {
        case InstructionOpcode::AND:
        case InstructionOpcode::BIC:
            ops = 0b00;
            break;
        case InstructionOpcode::ORR:
        case InstructionOpcode::ORN:
            ops = 0b01;
            break;
        case InstructionOpcode::EOR:
        case InstructionOpcode::EON:
            ops = 0b10;
            break;
        default:
            return fail(EncodeError::InvalidInstruction);
    }

    switch (layout) {
        case OperandLayout::REG_REG_REG: {
            const auto& rm =
                std::get<RegisterOperand>(operands[2]);

            const auto rmEncoded = getRegisterID(rm);
            if (!rmEncoded) {
                return fail(EncodeError::InvalidOperands);
            }

            return wordToBytes(
                LogicalShiftedRegisterLayout {
                    .sf    = sf,
                    .ops   = ops,
                    .shift = 0,
                    .n     = invert,
                    .rm    = *rmEncoded,
                    .imm6  = 0,
                    .rn    = *rnEncoded,
                    .rd    = *rdEncoded
                }.encode()
            );
        }

        case OperandLayout::REG_REG_SHIFTED_REG: {
            const auto& rm =
                std::get<ShiftedRegisterOperand>(operands[2]);

            const auto rmEncoded = getRegisterID(rm.reg);
            if (!rmEncoded) {
                return fail(EncodeError::InvalidOperands);
            }

            return wordToBytes(
                LogicalShiftedRegisterLayout {
                    .sf    = sf,
                    .ops   = ops,
                    .shift = static_cast<std::uint8_t>(rm.shiftType),
                    .n     = invert,
                    .rm    = *rmEncoded,
                    .imm6  = static_cast<std::uint8_t>(rm.shamt),
                    .rn    = *rnEncoded,
                    .rd    = *rdEncoded
                }.encode()
            );
        }

        case OperandLayout::REG_REG_IMM: {
            const auto& imm =
                std::get<ImmediateOperand>(operands[2]);

            const auto encodedImm =
                encodeLogicalImmediate(
                    imm.value,
                    rd.width
                );

            if (!encodedImm) {
                return fail(EncodeError::InvalidImmediate);
            }

            return wordToBytes(
                LogicalImmediateLayout {
                    .sf   = sf,
                    .ops  = ops,
                    .n    = encodedImm->n,
                    .immr = encodedImm->immr,
                    .imms = encodedImm->imms,
                    .rn   = *rnEncoded,
                    .rd   = *rdEncoded
                }.encode()
            );
        }

        default:
            return fail(EncodeError::InvalidOperandLayout);
    }
    std::unreachable();
}

EncodeResult
ARM64Encoder::encodeShift(
    const ARM64Instruction& instruction
) const {
    const auto opcode    = instruction.getOpcode();
    const auto layout    = instruction.getLayout();
    const auto& operands = instruction.getOperands();

    const auto& rd = std::get<RegisterOperand>(operands[0]);
    const auto& rn = std::get<RegisterOperand>(operands[1]);

    const bool sf = (rd.width == RegisterWidth::X);

    const auto rdEncoded = getRegisterID(rd);
    const auto rnEncoded = getRegisterID(rn);

    if (!rdEncoded || !rnEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    switch (layout) {
        case OperandLayout::REG_REG_REG: {
            const auto& rm =
                std::get<RegisterOperand>(operands[2]);

            std::uint8_t shiftOpcode {};

            switch (opcode) {
                case InstructionOpcode::LSL:
                    shiftOpcode = 0b001000;
                    break;
                case InstructionOpcode::LSR:
                    shiftOpcode = 0b001001;
                    break;
                case InstructionOpcode::ASR:
                    shiftOpcode = 0b001010;
                    break;
                case InstructionOpcode::RORV:
                    shiftOpcode = 0b001011;
                    break;
                default:
                    return fail(EncodeError::UnsupportedOpcode);
            }

            const auto rmEncoded = getRegisterID(rm);
            if (!rmEncoded) {
                return fail(EncodeError::InvalidOperands);
            }

            return wordToBytes(
                ShiftRegisterOperandLayout {
                    .sf     = sf,
                    .rm     = *rmEncoded,
                    .opcode = shiftOpcode,
                    .rn     = *rnEncoded,
                    .rd     = *rdEncoded
                }.encode()
            );
        }

        case OperandLayout::REG_REG_IMM: {
            const auto& imm =
                std::get<ImmediateOperand>(operands[2]);

            const unsigned bits = sf ? 64 : 32;
            const auto shift =
                static_cast<unsigned>(imm.value);

            std::uint8_t ops  {};
            std::uint8_t immr {};
            std::uint8_t imms {};

            switch (opcode) {
                case InstructionOpcode::LSL:
                    ops  = 0b10;
                    immr = static_cast<std::uint8_t>(
                        (bits - shift) % bits
                    );
                    imms = static_cast<std::uint8_t>(
                        bits - 1 - shift
                    );
                    break;
                case InstructionOpcode::LSR:
                    ops  = 0b10;
                    immr = static_cast<std::uint8_t>(shift);
                    imms = static_cast<std::uint8_t>(bits - 1);
                    break;
                case InstructionOpcode::ASR:
                    ops  = 0b00;
                    immr = static_cast<std::uint8_t>(shift);
                    imms = static_cast<std::uint8_t>(bits - 1);
                    break;
                default:
                    return fail(EncodeError::UnsupportedOpcode);
            }

            return wordToBytes(
                ShiftImmediateLayout {
                    .sf   = sf,
                    .ops  = ops,
                    .n    = sf,
                    .immr = immr,
                    .imms = imms,
                    .rn   = *rnEncoded,
                    .rd   = *rdEncoded
                }.encode()
            );
        }

        default:
            return fail(EncodeError::InvalidOperandLayout);
    }
    std::unreachable();
}

EncodeResult
ARM64Encoder::encodeMoveWide(
    const ARM64Instruction& instruction
) const {
    const auto opcode    = instruction.getOpcode();
    const auto layout    = instruction.getLayout();
    const auto& operands = instruction.getOperands();

    const auto& rd  = std::get<RegisterOperand>(operands[0]);
    const auto& imm = std::get<ImmediateOperand>(operands[1]);

    const bool sf = (rd.width == RegisterWidth::X);

    const auto rdEncoded = getRegisterID(rd);
    if (!rdEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    std::uint8_t ops {};

    switch (opcode) {
        case InstructionOpcode::MOVN:
            ops = 0b00;
            break;
        case InstructionOpcode::MOVZ:
            ops = 0b10;
            break;
        case InstructionOpcode::MOVK:
            ops = 0b11;
            break;
        default:
            return fail(EncodeError::UnsupportedOpcode);
    }

    std::uint8_t hw {};

    switch (layout) {
        case OperandLayout::REG_IMM:
            hw = 0;
            break;

        case OperandLayout::REG_IMM_IMM: {
            const auto& shift =
                std::get<ImmediateOperand>(operands[2]);

            hw = static_cast<std::uint8_t>(
                shift.value / 16
            );
            break;
        }

        default:
            return fail(EncodeError::InvalidOperandLayout);
    }

    return wordToBytes(
        MoveWideImmediateLayout {
            .sf    = sf,
            .ops   = ops,
            .hw    = hw,
            .imm16 = static_cast<std::uint16_t>(imm.value),
            .rd    = *rdEncoded
        }.encode()
    );
}

EncodeResult
ARM64Encoder::encodeMove(
    const ARM64Instruction& instruction
) const {
    const auto layout    = instruction.getLayout();
    const auto& operands = instruction.getOperands();

    const auto& rd = std::get<RegisterOperand>(operands[0]);

    const bool sf = (rd.width == RegisterWidth::X);

    const auto rdEncoded = getRegisterID(rd);
    if (!rdEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    switch (layout) {
        case OperandLayout::REG_REG: {
            const auto& rn =
                std::get<RegisterOperand>(operands[1]);

            const auto rnEncoded = getRegisterID(rn);
            if (!rnEncoded) {
                return fail(EncodeError::InvalidOperands);
            }

            if (rd.getRegisterType() == RegisterType::SP ||
                rn.getRegisterType() == RegisterType::SP) {
                return wordToBytes(
                    AddSubImmediateLayout {
                        .sf    = sf,
                        .s     = false,
                        .op    = false,
                        .sh    = false,
                        .imm12 = 0,
                        .rn    = *rnEncoded,
                        .rd    = *rdEncoded
                    }.encode()
                );
            }

            return wordToBytes(
                LogicalShiftedRegisterLayout {
                    .sf    = sf,
                    .ops   = 0b01,
                    .shift = 0,
                    .n     = false,
                    .rm    = *rnEncoded,
                    .imm6  = 0,
                    .rn    = 31,
                    .rd    = *rdEncoded
                }.encode()
            );
        }

        case OperandLayout::REG_IMM: {
            const auto& imm =
                std::get<ImmediateOperand>(operands[1]);

            const std::uint64_t value = imm.value;

            if (rd.getRegisterType() != RegisterType::SP) {
                const auto encodedImm =
                    encodeMoveWideImmediate(value, rd.width);

                if (encodedImm) {
                    return wordToBytes(
                        MoveWideImmediateLayout {
                            .sf    = sf,
                            .ops   = encodedImm->ops,
                            .hw    = encodedImm->hw,
                            .imm16 = encodedImm->imm16,
                            .rd    = *rdEncoded
                        }.encode()
                    );
                }
            }

            if (rd.getRegisterType() != RegisterType::ZR) {
                const auto encodedImm =
                    encodeLogicalImmediate(value, rd.width);

                if (encodedImm) {
                    return wordToBytes(
                        LogicalImmediateLayout {
                            .sf   = sf,
                            .ops  = 0b01,
                            .n    = encodedImm->n,
                            .immr = encodedImm->immr,
                            .imms = encodedImm->imms,
                            .rn   = 31,
                            .rd   = *rdEncoded
                        }.encode()
                    );
                }
            }

            return fail(EncodeError::InvalidImmediate);
        }

        default:
            return fail(EncodeError::InvalidOperandLayout);
    }
    std::unreachable();
}

EncodeResult
ARM64Encoder::encodeMemory(
    const ARM64Instruction& instruction
) const {
    const auto opcode    = instruction.getOpcode();
    const auto layout    = instruction.getLayout();
    const auto& operands = instruction.getOperands();

    const auto& rt = std::get<RegisterOperand>(operands[0]);

    const bool sf = (rt.width == RegisterWidth::X);

    const auto rtEncoded = getRegisterID(rt);
    if (!rtEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    std::uint8_t size {};
    std::uint8_t opc  {};

    switch (opcode) {
        // Store instructions.
        case InstructionOpcode::STR:
            size = sf ? 0b11 : 0b10;
            opc  = 0b00;
            break;
        case InstructionOpcode::STRB:
            size = 0b00;
            opc  = 0b00;
            break;
        case InstructionOpcode::STRH:
            size = 0b01;
            opc  = 0b00;
            break;
        // Load instructions.
        case InstructionOpcode::LDR:
            size = sf ? 0b11 : 0b10;
            opc  = 0b01;
            break;
        case InstructionOpcode::LDRB:
            size = 0b00;
            opc  = 0b01;
            break;
        case InstructionOpcode::LDRH:
            size = 0b01;
            opc  = 0b01;
            break;
        // Signed load instructions.
        case InstructionOpcode::LDRSB:
            size = 0b00;
            opc  = sf ? 0b10 : 0b11;
            break;
        case InstructionOpcode::LDRSH:
            size = 0b01;
            opc  = sf ? 0b10 : 0b11;
            break;
        default:
            return fail(EncodeError::UnsupportedOpcode);
    }

    // PC-relative load.
    if (layout == OperandLayout::REG_IMM) {
        if (opcode != InstructionOpcode::LDR) {
            return fail(EncodeError::InvalidOperandLayout);
        }

        const auto& imm =
            std::get<ImmediateOperand>(operands[1]);

        const auto offset =
            std::bit_cast<std::int64_t>(imm.value);

        return wordToBytes(
            LoadPCRelativeOffsetLayout {
                .opc   = static_cast<std::uint8_t>(sf),
                .imm19 = static_cast<std::uint32_t>(
                    offset / 4
                ) & 0x7FFFFu,
                .rt    = *rtEncoded
            }.encode()
        );
    }

    // Common load/store memory operand.
    const auto* mem =
        std::get_if<MemoryOperand>(&operands[1]);

    if (mem == nullptr) {
        return fail(EncodeError::InvalidOperandLayout);
    }

    const auto rnEncoded = getRegisterID(mem->base);
    if (!rnEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    const unsigned accessSize = 1u << size;

    return std::visit(
        [&](const auto& offset) -> EncodeResult {
            using T = std::decay_t<decltype(offset)>;

            if constexpr (
                std::is_same_v<T, ImmediateMemoryOffsetOperand>
            ) {
                switch (offset.mode) {
                    case AddressingMode::Offset:
                        return wordToBytes(
                            MemoryUnsignedImmediateOffsetLayout {
                                .size  = size,
                                .opc   = opc,
                                .imm12 = static_cast<std::uint16_t>(
                                    offset.value / accessSize
                                ),
                                .rn    = *rnEncoded,
                                .rt    = *rtEncoded
                            }.encode()
                        );

                    case AddressingMode::PreIndexed:
                    case AddressingMode::PostIndexed:
                        return wordToBytes(
                            MemorySignedImmediateOffsetLayout {
                                .size = size,
                                .opc  = opc,
                                .imm9 = static_cast<std::uint16_t>(
                                    offset.value & 0x1FF
                                ),
                                .mode = static_cast<std::uint8_t>(
                                    offset.mode ==
                                        AddressingMode::PreIndexed
                                            ? 0b11
                                            : 0b01
                                ),
                                .rn = *rnEncoded,
                                .rt = *rtEncoded
                            }.encode()
                        );

                    default:
                        return std::unexpected(
                            EncodeError::InvalidOperandLayout
                        );
                }
            } else if constexpr (
                std::is_same_v<T, ExtendedRegisterOperand>
            ) {
                const auto offsetRegEncoded = getRegisterID(offset.reg);
                if (!offsetRegEncoded) {
                    return fail(EncodeError::InvalidOperands);
                }

                return wordToBytes(
                    MemoryRegisterOffsetLayout {
                        .size   = size,
                        .opc    = opc,
                        .rm     = *offsetRegEncoded,
                        .option = static_cast<std::uint8_t>(
                            offset.extendType
                        ),
                        .s      = static_cast<std::uint8_t>(
                            offset.shamt != 0
                        ),
                        .rn     = *rnEncoded,
                        .rt     = *rtEncoded
                    }.encode()
                );
            } else if constexpr (
                std::is_same_v<T, ShiftedRegisterOperand>
            ) {
                const auto offsetRegEncoded = getRegisterID(offset.reg);
                if (!offsetRegEncoded) {
                    return fail(EncodeError::InvalidOperands);
                }

                return wordToBytes(
                    MemoryRegisterOffsetLayout {
                        .size   = size,
                        .opc    = opc,
                        .rm     = *offsetRegEncoded,
                        .option = 0b011,
                        .s      = static_cast<std::uint8_t>(
                            offset.shamt != 0
                        ),
                        .rn     = *rnEncoded,
                        .rt     = *rtEncoded
                    }.encode()
                );
            } else {
                return std::unexpected(
                    EncodeError::InvalidOperandLayout
                );
            }
        },
        mem->offset
    );
}

EncodeResult
ARM64Encoder::encodeBranch(
    const ARM64Instruction& instruction
) const {
    const auto opcode    = instruction.getOpcode();
    const auto layout    = instruction.getLayout();
    const auto& operands = instruction.getOperands();

    switch (opcode) {
        case InstructionOpcode::B:
        case InstructionOpcode::BL: {
            const auto& imm =
                std::get<ImmediateOperand>(operands[0]);

            const auto offset =
                std::bit_cast<std::int64_t>(imm.value);

            return wordToBytes(
                UnconditionalBranchImmediateLayout {
                    .op = static_cast<std::uint8_t>(
                        opcode == InstructionOpcode::BL
                    ),
                    .imm26 = static_cast<std::uint32_t>(
                        offset / 4
                    ) & 0x03FFFFFFu
                }.encode()
            );
        }

        case InstructionOpcode::B_COND: {
            const auto& cond =
                std::get<ConditionOperand>(operands[0]);

            const auto& imm =
                std::get<ImmediateOperand>(operands[1]);

            const auto offset =
                std::bit_cast<std::int64_t>(imm.value);

            return wordToBytes(
                ConditionalBranchImmediateLayout {
                    .imm19 = static_cast<std::uint32_t>(
                        offset / 4
                    ) & 0x7FFFFu,
                    .cond = static_cast<std::uint8_t>(
                        cond.code
                    )
                }.encode()
            );
        }

        case InstructionOpcode::BR:
        case InstructionOpcode::BLR:
        case InstructionOpcode::RET: {
            std::uint8_t opc {};

            switch (opcode) {
                case InstructionOpcode::BR:  opc = 0b0000; break;
                case InstructionOpcode::BLR: opc = 0b0001; break;
                case InstructionOpcode::RET: opc = 0b0010; break;
                default:
                    std::unreachable();
            }

            // RET without operands defaults to X30.
            const bool implicitReturn = opcode == InstructionOpcode::RET &&
                                        layout == OperandLayout::NONE;
            const auto rnEncoded = implicitReturn
                ? std::optional<std::uint8_t>{30}
                : getRegisterID(std::get<RegisterOperand>(operands[0]));

            if (!rnEncoded) {
                return fail(EncodeError::InvalidOperands);
            }

            return wordToBytes(
                UnconditionalBranchRegisterLayout {
                    .opc = opc,
                    .rn  = *rnEncoded
                }.encode()
            );
        }

        default:
            return fail(EncodeError::UnsupportedOpcode);
    }
    std::unreachable();
}

EncodeResult
ARM64Encoder::encodeCompare(
    const ARM64Instruction& instruction
) const {
    const auto opcode    = instruction.getOpcode();
    const auto& operands = instruction.getOperands();

    const auto& rn = std::get<RegisterOperand>(operands[0]);

    const bool sf = (rn.width == RegisterWidth::X);
    const bool op = (opcode == InstructionOpcode::CMP);

    const auto rnEncoded = getRegisterID(rn);
    if (!rnEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    return std::visit(
        [&](const auto& operand) -> EncodeResult {
            using T = std::decay_t<decltype(operand)>;

            if constexpr (
                std::is_same_v<T, ImmediateOperand>
            ) {
                const bool sh = operand.value > 0xFFF;

                return wordToBytes(
                    CmpCmnImmediateLayout {
                        .sf    = sf,
                        .op    = op,
                        .sh    = sh,
                        .imm12 = static_cast<std::uint16_t>(
                            sh ? operand.value >> 12
                               : operand.value
                        ),
                        .rn    = *rnEncoded
                    }.encode()
                );
            } else if constexpr (
                std::is_same_v<T, RegisterOperand>
            ) {
                const auto rmEncoded = getRegisterID(operand);
                if (!rmEncoded) {
                    return fail(EncodeError::InvalidOperands);
                }

                return wordToBytes(
                    CmpCmnShiftedRegisterLayout {
                        .sf    = sf,
                        .op    = op,
                        .shift = 0,
                        .rm    = *rmEncoded,
                        .imm6  = 0,
                        .rn    = *rnEncoded
                    }.encode()
                );
            } else if constexpr (
                std::is_same_v<T, ShiftedRegisterOperand>
            ) {
                const auto rmEncoded = getRegisterID(operand.reg);
                if (!rmEncoded) {
                    return fail(EncodeError::InvalidOperands);
                }

                return wordToBytes(
                    CmpCmnShiftedRegisterLayout {
                        .sf    = sf,
                        .op    = op,
                        .shift = static_cast<std::uint8_t>(
                            operand.shiftType
                        ),
                        .rm    = *rmEncoded,
                        .imm6  = static_cast<std::uint8_t>(
                            operand.shamt
                        ),
                        .rn    = *rnEncoded
                    }.encode()
                );
            } else if constexpr (
                std::is_same_v<T, ExtendedRegisterOperand>
            ) {
                const auto rmEncoded = getRegisterID(operand.reg);
                if (!rmEncoded) {
                    return fail(EncodeError::InvalidOperands);
                }

                return wordToBytes(
                    CmpCmnExtendedRegisterLayout {
                        .sf     = sf,
                        .op     = op,
                        .rm     = *rmEncoded,
                        .option = static_cast<std::uint8_t>(
                            operand.extendType
                        ),
                        .imm3   = static_cast<std::uint8_t>(
                            operand.shamt
                        ),
                        .rn     = *rnEncoded
                    }.encode()
                );
            } else {
                return fail(EncodeError::InvalidOperandLayout);
            }
        },
        operands[1]
    );
}

EncodeResult
ARM64Encoder::encodeConditionalSet(
    const ARM64Instruction& instruction
) const {
    const auto& operands = instruction.getOperands();

    const auto& rd   = std::get<RegisterOperand>(operands[0]);
    const auto& cond = std::get<ConditionOperand>(operands[1]);

    const bool sf = (rd.width == RegisterWidth::X);

    const auto condEncoded = static_cast<std::uint8_t>(
        static_cast<std::uint8_t>(cond.code) ^ 0b0001
    );
    const auto rdEncoded = getRegisterID(rd);
    if (!rdEncoded) {
        return fail(EncodeError::InvalidOperands);
    }

    return wordToBytes(
        ConditionalSetLayout {
            .sf   = sf,
            .cond = condEncoded,
            .rd   = *rdEncoded
        }.encode()
    );
}

EncodeResult
ARM64Encoder::encodeUnaryRegister(const ARM64Instruction& instruction) const {
    const auto operands = instruction.getOperands();
    const auto& rd = std::get<RegisterOperand>(operands[0]);
    const auto rdID = getRegisterID(rd);
    const auto rnID = getRegisterID(std::get<RegisterOperand>(operands[1]));
    if (!rdID || !rnID) {
        return fail(EncodeError::InvalidOperands);
    }

    const bool sf = rd.width == RegisterWidth::X;
    std::uint8_t opcode;
    switch (instruction.getOpcode()) {
        case InstructionOpcode::RBIT: opcode = 0; break;
        case InstructionOpcode::REV:  opcode = sf ? 3 : 2; break;
        case InstructionOpcode::CLZ:  opcode = 4; break;
        default: return fail(EncodeError::UnsupportedOpcode);
    }
    return wordToBytes(DataProcessingOneSourceLayout{sf, opcode, *rnID, *rdID}.encode());
}

EncodeResult
ARM64Encoder::encodeConditionalSelect(const ARM64Instruction& instruction) const {
    const auto operands = instruction.getOperands();
    const auto& rd = std::get<RegisterOperand>(operands[0]);
    const auto rdID = getRegisterID(rd);
    const auto rnID = getRegisterID(std::get<RegisterOperand>(operands[1]));
    const auto rmID = getRegisterID(std::get<RegisterOperand>(operands[2]));
    if (!rdID || !rnID || !rmID) {
        return fail(EncodeError::InvalidOperands);
    }

    return wordToBytes(ConditionalSelectLayout{
        .sf = rd.width == RegisterWidth::X,
        .rm = *rmID,
        .cond = static_cast<std::uint8_t>(std::get<ConditionOperand>(operands[3]).code),
        .rn = *rnID,
        .rd = *rdID
    }.encode());
}

EncodeResult
ARM64Encoder::encodeSystem(
    const ARM64Instruction& instruction
) const {
    const auto  opcode   = instruction.getOpcode();
    const auto& operands = instruction.getOperands();

    switch (opcode) {
        case InstructionOpcode::NOP:
            return wordToBytes(
                NopLayout{}.encode()
            );

        case InstructionOpcode::DMB: {
            const auto& imm =
                std::get<ImmediateOperand>(operands[0]);

            return wordToBytes(
                DmbLayout {
                    .CRm = static_cast<std::uint8_t>(imm.value)
                }.encode()
            );
        }

        default:
            return fail(EncodeError::UnsupportedOpcode);
    }
}

}
}
