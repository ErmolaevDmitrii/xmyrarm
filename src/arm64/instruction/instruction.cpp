#include "arm64/instruction/instruction.hpp"

namespace xmyrarm {
namespace arm64 {

using L = OperandLayout;

std::optional<ARM64Instruction>
ARM64Instruction::withAllocatedRegisters(
    const std::function<std::optional<PhysicalRegister>(VirtualRegister)>& lookup
) const {
    const auto replace = [&](RegisterOperand& operand) {
        const auto* virtualRegister = std::get_if<VirtualRegister>(&operand.reg);
        if (!virtualRegister) {
            return true;
        }

        const auto physical = lookup(*virtualRegister);
        if (!physical || physical->type != RegisterType::GPR || !physical->isValid()) {
            return false;
        }

        operand.reg = *physical;
        return true;
    };

    ARM64Instruction rewritten(*this);
    for (auto& operand : rewritten.operands_) {
        const bool replaced = std::visit([&](auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, RegisterOperand>) {
                return replace(value);
            } else if constexpr (std::is_same_v<T, ShiftedRegisterOperand> ||
                                 std::is_same_v<T, ExtendedRegisterOperand>) {
                return replace(value.reg);
            } else if constexpr (std::is_same_v<T, MemoryOperand>) {
                return replace(value.base) && std::visit([&](auto& offset) {
                    using Offset = std::decay_t<decltype(offset)>;
                    if constexpr (std::is_same_v<Offset, ImmediateMemoryOffsetOperand>) {
                        return true;
                    } else {
                        return replace(offset.reg);
                    }
                }, value.offset);
            } else if constexpr (std::is_same_v<T, GuestMemoryOperand>) {
                return replace(value.address);
            } else if constexpr (std::is_same_v<T, GuestBranchTargetOperand>) {
                auto* target = std::get_if<RegisterOperand>(&value.target);
                return !target || replace(*target);
            } else {
                return true;
            }
        }, operand);
        if (!replaced) {
            return std::nullopt;
        }
    }
    return rewritten;
}

[[nodiscard]]
static constexpr ValidationResult fail(ValidationError error) noexcept {
    return std::unexpected(error);
}

template<typename... Registers>
[[nodiscard]]
constexpr bool haveSameWidth(
    const RegisterOperand& first, const Registers&... rest
) noexcept {
    return ((first.width == rest.width) && ...);
}

template<typename... Registers>
[[nodiscard]]
constexpr bool excludeRegisterType(
    const RegisterType& type, const Registers&... regs
) noexcept {
    return ((regs.getRegisterType() != type) && ...);
}

[[nodiscard]]
constexpr unsigned registerBits(const RegisterWidth& width) noexcept {
    return static_cast<unsigned>(width);
}

[[nodiscard]]
constexpr std::uint64_t bitMask(const unsigned& bits) noexcept {
    return bits == 64 ? ~std::uint64_t(0) : (std::uint64_t(1) << bits) - 1;
}

[[nodiscard]]
constexpr unsigned memoryAccessSize(
    InstructionOpcode opcode,
    RegisterWidth     width
) noexcept {
    switch (opcode) {
        case InstructionOpcode::LDRB:
        case InstructionOpcode::LDRSB:
        case InstructionOpcode::STRB:
            return 1;
        case InstructionOpcode::LDRH:
        case InstructionOpcode::LDRSH:
        case InstructionOpcode::STRH:
            return 2;
        case InstructionOpcode::LDR:
        case InstructionOpcode::STR:
            return registerBits(width) / 8;
        default: return 0;
    }
}

[[nodiscard]]
constexpr bool isArithmeticImmediate(const std::uint64_t& value) noexcept {
    return value <= 0xFFF ||
        ((value & 0xFFF) == 0 && (value >> 12) <= 0xFFF);
}

[[nodiscard]]
constexpr bool
isLogicalImmediate(
    const std::uint64_t& value,
    const RegisterWidth& width
) noexcept {
    const unsigned bits = registerBits(width);

    if (bits != 32 && bits != 64) {
        return false;
    }

    const auto mask = bitMask(bits);

    if (value > mask || value == 0 || value == mask) {
        return false;
    }

    for (std::size_t size = 2; size <= bits; size *= 2) {
        const auto pattern = value & bitMask(size);

        std::uint64_t repeated = 0;

        for(std::size_t i = 0; i < bits; i+= size) {
            repeated |= pattern << i;
        }

        if (repeated != value) {
            continue;
        }

        const auto rotated = (pattern >> 1) | ((pattern & 1) << (size - 1));
        if (std::popcount(pattern ^ rotated) == 2)
            return true;
    }

    return false;
}

[[nodiscard]]
constexpr bool isWideMoveImmediate(
    std::uint64_t value,
    RegisterWidth width
) noexcept {
    const unsigned bits = registerBits(width);

    if (bits != 32 && bits != 64) {
        return false;
    }

    const auto mask = bitMask(bits);
    if (value > mask) {
        return false;
    }

    for (std::size_t shift = 0; shift < bits; shift += 16) {
        const auto field = std::uint64_t{0xFFFF} << shift;

        if ((value & ~field) == 0) {
            return true; // MOVZ
        }
        if (((~value & mask) & ~field) == 0) {
            return true; // MOVN
        }
    }
    return false;
}

[[nodiscard]]
constexpr bool isShiftAmountValid(
    RegisterWidth width,
    std::uint64_t amount
) noexcept {
    return (width == RegisterWidth::W || width == RegisterWidth::X) &&
            amount < registerBits(width);
}

ValidationResult
ARM64Instruction::validateInstruction(void) const noexcept {
    if (!isValidOpcode()) {
        return fail(ValidationError::UnsupportedOpcode);
    }

    if(!isLayoutSupported(opcode_, layout_)) {
        return fail(ValidationError::InvalidOperandLayout);
    }

    for (Operand i : operands_) {
        if (!isValidOperand(i)) {
            return fail(ValidationError::UnsupportedOperand);
        }
    }

    return validateOperands();
}

[[nodiscard]]
bool
ARM64Instruction::isValidOpcode(void) const noexcept {
    return !getSupportedLayouts(opcode_).empty();
}

[[nodiscard]]
ValidationResult
ARM64Instruction::validateOperands(void) const noexcept {
    using O = InstructionOpcode;

    switch(opcode_) {
        case O::ADD:
        case O::SUB:
            return validateArithmetics();
        case O::MUL:
        case O::SMULL:
        case O::UMULL:
        case O::SDIV:
        case O::UDIV:
        case O::MSUB:
            return validateMultiplyDivide();
        case O::AND:
        case O::ORR:
        case O::EOR:
        case O::BIC:
        case O::ORN:
        case O::EON:
            return validateLogical();
        case O::LSL:
        case O::LSR:
        case O::ASR:
        case O::RORV:
            return validateShift();
        case O::CLZ:
        case O::RBIT:
        case O::REV:
            return validateUnaryRegister();
        case O::MOV:
            return validateMove();
        case O::MOVZ:
        case O::MOVK:
        case O::MOVN:
            return validateMoveWide();
        case O::CMP:
        case O::CMN:
            return validateCompare();
        case O::CSET:
            return validateConditionalSet();
        case O::CSEL:
            return validateConditionalSelect();
        case O::LDR:
        case O::LDRB:
        case O::LDRH:
        case O::LDRSB:
        case O::LDRSH:
        case O::STR:
        case O::STRB:
        case O::STRH:
            return validateMemory();
        case O::B:
        case O::B_COND:
        case O::BL:
            return validateDirectBranch();
        case O::BR:
        case O::BLR:
        case O::RET:
            return validateIndirectBranch();
        case O::NOP:
            return {};
        case O::DMB:
            return validateBarrier();
        default:
            return std::unexpected(
                ValidationError::UnsupportedOpcode
            );
    }
}

[[nodiscard]]
ValidationResult
ARM64Instruction::validateMultiplyDivide() const noexcept {
    const bool widening = opcode_ == InstructionOpcode::SMULL ||
                          opcode_ == InstructionOpcode::UMULL;
    for (std::size_t index = 0; index < operands_.size(); ++index) {
        const auto& reg = std::get<RegisterOperand>(operands_[index]);
        if (reg.getRegisterType() == RegisterType::SP) {
            return fail(ValidationError::InvalidRegister);
        }
        const auto width = widening && index == 0 ? RegisterWidth::X : RegisterWidth::W;
        if (reg.width != width) {
            return fail(ValidationError::InvalidRegisterWidth);
        }
    }
    return {};
}

[[nodiscard]]
ValidationResult validateRegisterPair(
    const RegisterOperand& rn,
    const RegisterOperand& rm
) noexcept {
    if (!haveSameWidth(rn, rm)) {
        return fail(ValidationError::RegisterWidthMismatch);
    }
    if(!excludeRegisterType(RegisterType::SP, rn, rm)) {
        return fail(ValidationError::InvalidRegister);
    }
    return {};
}

[[nodiscard]]
ValidationResult validateShiftedSource(
    const RegisterOperand&        rn,
    const ShiftedRegisterOperand& rm,
    bool                          allowROR
) noexcept {
    if (auto result = validateRegisterPair(rn, rm.reg); !result) return result;
    switch (rm.shiftType) {
        case ShiftedRegisterType::LSL:
        case ShiftedRegisterType::LSR:
        case ShiftedRegisterType::ASR:
            break;
        case ShiftedRegisterType::ROR:
            if (!allowROR) {
                return fail(ValidationError::InvalidShiftType);
            }
            break;
        default:
         return fail(ValidationError::InvalidShiftType);
    }

    if (!isShiftAmountValid(rn.width, rm.shamt)) {
        return fail(ValidationError::InvalidShiftAmount);
    }
    return {};
}

[[nodiscard]]
ValidationResult
validateArithmeticExtendedSource (
    const RegisterOperand&         rn,
    const ExtendedRegisterOperand& rm
) noexcept {
    if (rn.getRegisterType()     == RegisterType::ZR ||
        rm.reg.getRegisterType() == RegisterType::SP) {
        return fail(ValidationError::InvalidRegister);
    }

    if (rm.shamt > 4) {
        return fail(ValidationError::InvalidShiftAmount);
    }

    RegisterWidth expectedWidth = RegisterWidth::W;
    switch (rm.extendType) {
        case ExtendedRegisterType::UXTB:
        case ExtendedRegisterType::UXTH:
        case ExtendedRegisterType::UXTW:
        case ExtendedRegisterType::SXTB:
        case ExtendedRegisterType::SXTH:
        case ExtendedRegisterType::SXTW:
            break;
        case ExtendedRegisterType::UXTX:
        case ExtendedRegisterType::SXTX:
            // In 32-bit ADD/SUB all Rm operands use W registers.
            expectedWidth = rn.width;
            break;
        default:
            return fail(ValidationError::InvalidExtension);
    }
    if (rm.reg.width != expectedWidth) {
        return fail(ValidationError::RegisterWidthMismatch);
    }
    return {};
}

[[nodiscard]]
ValidationResult
validatePCRelativeOffset(
    const std::uint64_t& value,
    const unsigned&      fieldBits
) noexcept {
    // ImmediateOperand stores signed byte displacements as uint64_t bits.
    const auto offset = std::bit_cast<std::int64_t>(value);

    if (offset % 4 != 0) {
        return fail(ValidationError::InvalidImmediate);
    }

    const auto scaled = offset / 4;
    const auto limit  = std::int64_t{1} << (fieldBits - 1);

    if (scaled < -limit || scaled >= limit) {
        return fail(ValidationError::InvalidImmediate);
    }

    return {};
}

[[nodiscard]]
ValidationResult
validateMemoryOffset(
    const ExtendedRegisterOperand& offset,
    const unsigned&                accessSize
) noexcept {
    if (offset.reg.getRegisterType() == RegisterType::SP) {
        return fail(ValidationError::InvalidRegister);
    }

    switch (offset.extendType) {
        case ExtendedRegisterType::UXTW:
        case ExtendedRegisterType::SXTW:
            if (offset.reg.width != RegisterWidth::W) {
                return fail(ValidationError::InvalidRegisterWidth);
            }
            break;
        case ExtendedRegisterType::UXTX:
        case ExtendedRegisterType::SXTX: // UXTX is the LSL addressing option.
            if (offset.reg.width != RegisterWidth::X) {
                return fail(ValidationError::InvalidRegisterWidth);
            }
            break;
        default:
            return fail(ValidationError::InvalidExtension);
    }

    if (offset.shamt != 0 &&
        offset.shamt != std::countr_zero(accessSize)) {
        return fail(ValidationError::InvalidShiftAmount);
    }

    return {};
}

[[nodiscard]]
ValidationResult
validateMemoryOffset(
    const ImmediateMemoryOffsetOperand& offset,
    unsigned                            accessSize
) noexcept {
    if (accessSize != 1 && accessSize != 2 &&
        accessSize != 4 && accessSize != 8) {
        return fail(ValidationError::InvalidMemoryOperand);
    }

    switch (offset.mode) {
        case AddressingMode::Offset:
            if (offset.value < 0 ||
                offset.value % accessSize != 0 ||
                offset.value / accessSize > 4095) {
                return fail(ValidationError::InvalidImmediate);
            }
            break;

        case AddressingMode::PreIndexed:
        case AddressingMode::PostIndexed:
            if (offset.value < -256 || offset.value > 255) {
                return fail(ValidationError::InvalidImmediate);
            }
            break;

        default:
            return fail(ValidationError::InvalidMemoryOperand);
    }

    return {};
}

[[nodiscard]]
ValidationResult
validateMemoryOffset(
    const ShiftedRegisterOperand& offset,
    unsigned                      accessSize
) noexcept {
    if (offset.reg.getRegisterType() == RegisterType::SP) {
        return fail(ValidationError::InvalidRegister);
    }

    if (offset.reg.width != RegisterWidth::X) {
        return fail(ValidationError::InvalidRegisterWidth);
    }

    if (offset.shiftType != ShiftedRegisterType::LSL) {
        return fail(ValidationError::InvalidShiftType);
    }

    if (accessSize != 1 && accessSize != 2 &&
        accessSize != 4 && accessSize != 8) {
        return fail(ValidationError::InvalidMemoryOperand);
    }

    const unsigned scale = std::countr_zero(accessSize);

    if (offset.shamt != 0 && offset.shamt != scale) {
        return fail(ValidationError::InvalidShiftAmount);
    }

    return {};
}

[[nodiscard]]
ValidationResult
validateArithmeticSources(
    const RegisterOperand& rn,
    const Operand&         source
) noexcept {
    return std::visit([&](const auto& src) -> ValidationResult {
        using T = std::decay_t<decltype(src)>;

        if constexpr (std::is_same_v<T, RegisterOperand>) {
            return validateRegisterPair(rn, src);
        } else if constexpr (std::is_same_v<T, ImmediateOperand>) {
            if (rn.getRegisterType() == RegisterType::ZR) {
                return fail(ValidationError::InvalidRegister);
            }
            if(!isArithmeticImmediate(src.value))
                return fail(ValidationError::InvalidImmediate);
            return {};
        } else if constexpr (std::is_same_v<T, ShiftedRegisterOperand>) {
            return validateShiftedSource(rn, src, false);
        } else if constexpr (std::is_same_v<T, ExtendedRegisterOperand>) {
            return validateArithmeticExtendedSource(rn, src);
        } else {
            return fail(ValidationError::InvalidOperandLayout);
        }
    }, source);
}

ValidationResult
ARM64Instruction::validateArithmetics(void) const noexcept {
    const auto& rd = std::get<RegisterOperand>(operands_[0]);
    const auto& rn = std::get<RegisterOperand>(operands_[1]);

    if (!haveSameWidth(rd, rn)) {
        return fail(ValidationError::RegisterWidthMismatch);
    }

    switch(layout_) {
        case OperandLayout::REG_REG_REG:
        case OperandLayout::REG_REG_SHIFTED_REG:
            if (rd.getRegisterType() == RegisterType::SP) {
                return fail(ValidationError::InvalidRegister);
            }
            break;
        case OperandLayout::REG_REG_IMM:
        case OperandLayout::REG_REG_EXTENDED_REG:
            if (rd.getRegisterType() == RegisterType::ZR) {
                return fail(ValidationError::InvalidRegister);
            }
            break;
        default:
            return fail(ValidationError::InvalidOperandLayout);
    }

    return validateArithmeticSources(rn, operands_[2]);
}

ValidationResult
ARM64Instruction::validateLogical(void) const noexcept {
    const auto& rd = std::get<RegisterOperand>(operands_[0]);
    const auto& rn = std::get<RegisterOperand>(operands_[1]);

    if (!haveSameWidth(rd, rn)) {
        return fail(ValidationError::RegisterWidthMismatch);
    }

    if (layout_ == OperandLayout::REG_REG_IMM) {
        if(rd.getRegisterType() == RegisterType::ZR ||
           rn.getRegisterType() == RegisterType::SP) {
            return fail(ValidationError::InvalidRegister);
        }

        const auto& imm = std::get<ImmediateOperand>(operands_[2]);

        if(!isLogicalImmediate(imm.value, rd.width)) {
            return fail(ValidationError::InvalidImmediate);
        }

        return {};
    }

    if (rd.getRegisterType() == RegisterType::SP) {
        return fail(ValidationError::InvalidRegister);
    }

    switch(layout_) {
        case OperandLayout::REG_REG_REG:
            return validateRegisterPair(
                rn,
                std::get<RegisterOperand>(operands_[2])
            );
        case OperandLayout::REG_REG_SHIFTED_REG:
            return validateShiftedSource(
                rn,
                std::get<ShiftedRegisterOperand>(operands_[2]),
                true
            );
        default:
            return fail(ValidationError::InvalidOperandLayout);
    }
}

ValidationResult
ARM64Instruction::validateShift(void) const noexcept {
    const auto& rd = std::get<RegisterOperand>(operands_[0]);
    const auto& rn = std::get<RegisterOperand>(operands_[1]);

    if (const auto& result = validateRegisterPair(rd, rn); !result) {
        return result;
    }

    switch(layout_) {
        case OperandLayout::REG_REG_REG:
            return validateRegisterPair(
                rn,
                std::get<RegisterOperand>(operands_[2])
            );
        case OperandLayout::REG_REG_IMM:
            if(!isShiftAmountValid(
                rd.width,
                std::get<ImmediateOperand>(operands_[2]).value
            )) {
                return fail(ValidationError::InvalidImmediate);
            }
            return {};
        default:
            return fail(ValidationError::InvalidOperandLayout);
    }
}

ValidationResult
ARM64Instruction::validateUnaryRegister() const noexcept {
    const auto& rd = std::get<RegisterOperand>(operands_[0]);
    const auto& rn = std::get<RegisterOperand>(operands_[1]);
    return validateRegisterPair(rd, rn);
}

ValidationResult
ARM64Instruction::validateConditionalSelect() const noexcept {
    const auto& rd = std::get<RegisterOperand>(operands_[0]);
    const auto& rn = std::get<RegisterOperand>(operands_[1]);
    const auto& rm = std::get<RegisterOperand>(operands_[2]);
    if (const auto result = validateRegisterPair(rd, rn); !result) {
        return result;
    }
    return validateRegisterPair(rn, rm);
}

ValidationResult
ARM64Instruction::validateCompare(void) const noexcept {
    const auto& rn = std::get<RegisterOperand>(operands_[0]);

    return validateArithmeticSources(rn, operands_[1]);
}

ValidationResult
ARM64Instruction::validateMove(void) const noexcept {
    const auto& rd = std::get<RegisterOperand>(operands_[0]);

    switch(layout_) {
        case OperandLayout::REG_REG: {
            const auto& rn = std::get<RegisterOperand>(operands_[1]);

            if (!haveSameWidth(rd, rn)) {
                return fail(ValidationError::RegisterWidthMismatch);
            }

            const RegisterType dst = rd.getRegisterType();
            const RegisterType src = rn.getRegisterType();

            if ((dst == RegisterType::SP && src == RegisterType::ZR) ||
                (dst == RegisterType::ZR && src == RegisterType::SP)) {
                return fail(ValidationError::InvalidRegister);
            }

            return {};
        }
        case OperandLayout::REG_IMM: {
            const auto value = std::get<ImmediateOperand>(operands_[1]).value;
            const bool wide  = (
                rd.getRegisterType() != RegisterType::SP &&
                isWideMoveImmediate(value, rd.width)
            );
            const bool logical = (
                rd.getRegisterType() != RegisterType::ZR &&
                isLogicalImmediate(value, rd.width)
            );

            if (!wide && !logical) {
                return fail(ValidationError::InvalidImmediate);
            }

            return {};
        }
        default:
            return fail(ValidationError::InvalidOperandLayout);
    }
}

ValidationResult
ARM64Instruction::validateMoveWide(void) const noexcept {
    const auto& rd = std::get<RegisterOperand>(operands_[0]);

    if (rd.getRegisterType() == RegisterType::SP) {
        return fail(ValidationError::InvalidRegister);
    }

    const auto& imm = std::get<ImmediateOperand>(operands_[1]);
    if (imm.value > 0xFFFF) {
        return fail(ValidationError::InvalidImmediate);
    }

    const auto shift = layout_ == OperandLayout::REG_IMM_IMM
        ? std::get<ImmediateOperand>(operands_[2]).value : 0;

    if (shift % 16 != 0 || shift >= registerBits(rd.width)) {
        return fail(ValidationError::InvalidShiftAmount);
    }

    return {};
}

ValidationResult
ARM64Instruction::validateConditionalSet(void) const noexcept {
    const auto& rd   = std::get<RegisterOperand> (operands_[0]);
    const auto& cond = std::get<ConditionOperand>(operands_[1]);

    if (rd.getRegisterType() == RegisterType::SP) {
        return fail(ValidationError::InvalidRegister);
    }

    if (static_cast<unsigned>(cond.code) >= 14) {
        return fail(ValidationError::InvalidCondition);
    }

    return {};
}

ValidationResult
ARM64Instruction::validateMemory() const noexcept {
    const auto& rt = std::get<RegisterOperand>(operands_[0]);

    if (rt.getRegisterType() == RegisterType::SP) {
        return fail(ValidationError::InvalidRegister);
    }

    if (rt.width != RegisterWidth::W &&
        rt.width != RegisterWidth::X) {
        return fail(ValidationError::InvalidRegisterWidth);
    }

    switch (opcode_) {
        case InstructionOpcode::LDRB:
        case InstructionOpcode::LDRH:
        case InstructionOpcode::STRB:
        case InstructionOpcode::STRH:
            if (rt.width != RegisterWidth::W) {
                return fail(ValidationError::InvalidRegisterWidth);
            }
            break;

        default:
            break;
    }

    const unsigned accessSize = memoryAccessSize(opcode_, rt.width);

    if (accessSize == 0) {
        return fail(ValidationError::InvalidMemoryOperand);
    }

    if (layout_ == OperandLayout::REG_GUEST_MEM ||
        layout_ == OperandLayout::REG_GUEST_REG) {
        return {};
    }

    if (layout_ == OperandLayout::REG_IMM) {
        if (opcode_ != InstructionOpcode::LDR) {
            return fail(ValidationError::InvalidOperandLayout);
        }

        return validatePCRelativeOffset(
            std::get<ImmediateOperand>(operands_[1]).value,
            19
        );
    }

    const auto& mem = std::get<MemoryOperand>(operands_[1]);

    if (mem.base.getRegisterType() == RegisterType::ZR) {
        return fail(ValidationError::InvalidRegister);
    }

    return std::visit(
        [&](const auto& offset) -> ValidationResult {
            using T = std::decay_t<decltype(offset)>;

            if constexpr (
                std::is_same_v<T, ImmediateMemoryOffsetOperand>
            ) {
                const bool writeback =
                    offset.mode == AddressingMode::PreIndexed ||
                    offset.mode == AddressingMode::PostIndexed;

                const bool registersOverlap =
                    rt.isPhysicalRegister() == mem.base.isPhysicalRegister() &&
                    rt.getRegisterType()       == RegisterType::GPR &&
                    mem.base.getRegisterType() == RegisterType::GPR &&
                    rt.getRegisterID()         == mem.base.getRegisterID();

                if (writeback && registersOverlap) {
                    return fail(
                        ValidationError::InvalidMemoryOperand
                    );
                }

                return validateMemoryOffset(offset, accessSize);
            }
            else if constexpr (
                std::is_same_v<T, ExtendedRegisterOperand> ||
                std::is_same_v<T, ShiftedRegisterOperand>
            ) {
                return validateMemoryOffset(offset, accessSize);
            }
            else {
                return fail(ValidationError::InvalidMemoryOperand);
            }
        },
        mem.offset
    );
}

ValidationResult
ARM64Instruction::validateDirectBranch(void) const noexcept {
    const bool conditional = (opcode_ == InstructionOpcode::B_COND);
    if (conditional) {
        const auto& condition = std::get<ConditionOperand>(operands_[0]);

        if (static_cast<unsigned>(condition.code) > 15) {
            return fail(ValidationError::InvalidCondition);
        }
    }

    const auto& target = operands_[conditional ? 1 : 0];
    if (const auto* guest = std::get_if<GuestBranchTargetOperand>(&target)) {
        if (!std::holds_alternative<GuestBranchTargetOperand::ImmediateTarget>(
                guest->target)) {
            return fail(ValidationError::InvalidOperandLayout);
        }
        return {};
    }

    return validatePCRelativeOffset(
        std::get<ImmediateOperand>(target).value,
        conditional ? 19 : 26
    );
}

ValidationResult
ARM64Instruction::validateIndirectBranch(void) const noexcept {
    if (layout_ == OperandLayout::NONE || layout_ == OperandLayout::GUEST_SYSCALL) {
        return {};
    }

    if (const auto* guest = std::get_if<GuestBranchTargetOperand>(&operands_[0])) {
        if (!std::holds_alternative<RegisterOperand>(guest->target)) {
            return fail(ValidationError::InvalidOperandLayout);
        }
        return {};
    }

    const auto& rn = std::get<RegisterOperand>(operands_[0]);

    if (rn.width != RegisterWidth::X) {
        return fail(ValidationError::InvalidRegisterWidth);
    }

    if (rn.getRegisterType() == RegisterType::SP) {
        return fail(ValidationError::InvalidRegister);
    }

    return {};
}

ValidationResult
ARM64Instruction::validateBarrier(void) const noexcept {
    const auto option = std::get<ImmediateOperand>(operands_[0]).value;

    if (option > 0xF || (option & 0b11) == 0) {
        return fail(ValidationError::InvalidImmediate);
    }

    return {};
}

}
}
