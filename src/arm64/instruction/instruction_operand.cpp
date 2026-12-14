#include "arm64/instruction/instruction_operand.hpp"

namespace xmyrarm {
namespace arm64 {

bool
PhysicalRegister::isValid(void) const noexcept {
    switch (type)
    {
    case RegisterType::GPR:
        return id < 31;
    case RegisterType::SP:
    case RegisterType::ZR:
        return id == 31;
    default:
        return false;
    }
}

bool
RegisterOperand::isValid(void) const noexcept {
    if (width != RegisterWidth::W &&
        width != RegisterWidth::X) {
        return false;
    }

    if (const auto* phys = std::get_if<PhysicalRegister>(&reg)) {
        return phys->isValid();
    }

    return isVirtualRegister();
}

bool
ShiftedRegisterOperand::isValid() const noexcept {
    return reg.isValid() &&
           reg.getRegisterType() != RegisterType::SP &&
           static_cast<std::uint8_t>(shiftType) <= 3 &&
           shamt < static_cast<std::uint8_t>(reg.width);
}

bool
ExtendedRegisterOperand::isValid(void) const noexcept {
    if (!reg.isValid() ||
        reg.getRegisterType() == RegisterType::SP ||
        shamt > 4) {
        return false;
    }

    switch (extendType)
    {
        case ExtendedRegisterType::UXTB:
        case ExtendedRegisterType::UXTH:
        case ExtendedRegisterType::UXTW:
        case ExtendedRegisterType::SXTB:
        case ExtendedRegisterType::SXTH:
        case ExtendedRegisterType::SXTW:
            return reg.width == RegisterWidth::W;
        case ExtendedRegisterType::UXTX:
        case ExtendedRegisterType::SXTX:
            return true;
        default:
            return false;
    }
}

bool
ImmediateMemoryOffsetOperand::isValid() const noexcept {
    return mode == AddressingMode::Offset     ||
           mode == AddressingMode::PreIndexed ||
           mode == AddressingMode::PostIndexed;
}

bool
MemoryOperand::isValid(void) const noexcept {
    if (!base.isValid() ||
        base.getRegisterType() == RegisterType::ZR ||
        base.width != RegisterWidth::X) {
        return false;
    }

    if (const auto* tmp =
        std::get_if<ImmediateMemoryOffsetOperand>(&offset)) {

        return tmp->isValid();
    }
    else if (const auto* tmp =
        std::get_if<ExtendedRegisterOperand>(&offset)) {

        if (!tmp->isValid() || tmp->shamt > 3) {
            return false;
        }

        switch (tmp->extendType) {
        case ExtendedRegisterType::UXTW:
        case ExtendedRegisterType::SXTW:
            return tmp->reg.width == RegisterWidth::W;

        case ExtendedRegisterType::UXTX:
        case ExtendedRegisterType::SXTX:
            return tmp->reg.width == RegisterWidth::X;

        default:
            return false;
        }
    }
    else if (const auto* tmp =
        std::get_if<ShiftedRegisterOperand>(&offset)) {

        return tmp->isValid() &&
                tmp->reg.width == RegisterWidth::X &&
                tmp->shiftType == ShiftedRegisterType::LSL &&
                tmp->shamt <= 3;
    }

    return false;
}

bool
GuestMemoryOperand::isValid(void) const noexcept {
    return address.isValid();
}

bool
GuestRegisterOperand::isValid(void) const noexcept {
    return true;
}

bool
ImmediateOperand::isValid(void) const noexcept {
    return true;
}

[[nodiscard]]
static constexpr bool isValidGuestAddress(
    std::uint64_t address,
    RegisterWidth width
) noexcept {
    return width == RegisterWidth::X ||
           (width == RegisterWidth::W &&
            address <= std::numeric_limits<std::uint32_t>::max());
}

bool
GuestBranchTargetOperand::isValid(void) const noexcept {
    if (const auto* immediate = std::get_if<ImmediateTarget>(&target)) {
        return isValidGuestAddress(immediate->address, immediate->width);
    }
    const auto* reg = std::get_if<RegisterOperand>(&target);
    return reg && reg->isValid();
}

bool
GuestSyscallOperand::isValid(void) const noexcept {
    return isValidGuestAddress(instructionPC, width) &&
           isValidGuestAddress(resumePC, width);
}

bool ConditionOperand::isValid() const noexcept {
    return static_cast<std::uint8_t>(code) <= static_cast<std::uint8_t>(ConditionCode::NV);
}

bool isValidOperand(const Operand& operand) noexcept {
    if (operand.valueless_by_exception()) {
        return false;
    }

    return std::visit(
        [](const auto& value) noexcept {
            return value.isValid();
        },
        operand
    );
}

}
}
