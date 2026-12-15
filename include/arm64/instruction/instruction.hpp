#ifndef ARM64_INSTRUCTION_INSTRUCTION_HPP
#define ARM64_INSTRUCTION_INSTRUCTION_HPP

#include <vector>
#include <initializer_list>
#include <span>
#include <expected>
#include <functional>
#include <optional>
#include  <utility>

#include "../../instruction.hpp"
#include "instruction_operand.hpp"
#include "instruction_opcode.hpp"
#include "instruction_operand_layouts.hpp"

namespace xmyrarm {
namespace arm64 {

enum class ValidationError : std::uint8_t {
    UnsupportedOpcode,
    UnsupportedOperand,
    InvalidOperandLayout,
    InvalidRegister,
    InvalidRegisterWidth,
    RegisterWidthMismatch,
    InvalidImmediate,
    InvalidShiftType,
    InvalidShiftAmount,
    InvalidExtension,
    InvalidCondition,
    InvalidMemoryOperand
};

using ValidationResult =
    std::expected<void, ValidationError>;

class ARM64Instruction final : public Instruction {
public:
    ARM64Instruction(
        InstructionOpcode              opcode,
        std::initializer_list<Operand> operands = {}
    ) : opcode_   (opcode),
        operands_ (operands),
        layout_   (getOperandLayout(operands_))
    {}

    ARM64Instruction(const ARM64Instruction&) = default;
    ARM64Instruction& operator=(const ARM64Instruction&) = default;

    ARM64Instruction(ARM64Instruction&& other) noexcept
    : opcode_   (other.opcode_),
      operands_ (std::move(other.operands_)),
      layout_   (std::exchange(
                    other.layout_,
                    OperandLayout::INVALID)
                )
    {}

    ARM64Instruction& operator=(ARM64Instruction&& other) noexcept {
        if (this != &other) {
            opcode_   = other.opcode_;
            operands_ = std::move(other.operands_);
            layout_   = std::exchange(
                other.layout_,
                OperandLayout::INVALID
            );
        }
        return *this;
    }

    [[nodiscard]]
    std::span<const Operand>
    getOperands(void) const & noexcept {
        return operands_;
    }

    std::span<const Operand>
    getOperands(void) const && = delete;

    [[nodiscard]]
    std::optional<ARM64Instruction> withAllocatedRegisters(
        const std::function<std::optional<PhysicalRegister>(VirtualRegister)>& lookup
    ) const;

    [[nodiscard]]
    Architecture architecture() const noexcept override {
        return Architecture::arm64;
    }

    [[nodiscard]]
    std::size_t size() const noexcept override {
        return 4;
    }

    [[nodiscard]]
    InstructionOpcode
    getOpcode(void) const noexcept {
        return opcode_;
    }

    [[nodiscard]]
    OperandLayout
    getLayout(void) const noexcept {
        return layout_;
    }

    [[nodiscard]]
    ValidationResult validateInstruction(void) const noexcept;

private:
    [[nodiscard]]
    bool isValidOpcode(void) const noexcept;

    [[nodiscard]]
    ValidationResult validateOperands(void) const noexcept;

    [[nodiscard]]
    ValidationResult validateArithmetics(void) const noexcept;
    ValidationResult validateMultiplyDivide() const noexcept;
    [[nodiscard]]

    ValidationResult validateLogical(void) const noexcept;
    [[nodiscard]]
    ValidationResult validateShift(void) const noexcept;
    [[nodiscard]]
    ValidationResult validateMove(void) const noexcept;
    [[nodiscard]]
    ValidationResult validateMoveWide(void) const noexcept;
    [[nodiscard]]
    ValidationResult validateCompare(void) const noexcept;
    [[nodiscard]]
    ValidationResult validateConditionalSet(void) const noexcept;
    ValidationResult validateUnaryRegister() const noexcept;
    ValidationResult validateConditionalSelect() const noexcept;
    [[nodiscard]]
    ValidationResult validateMemory(void) const noexcept;
    [[nodiscard]]
    ValidationResult validateDirectBranch(void) const noexcept;
    [[nodiscard]]
    ValidationResult validateIndirectBranch(void) const noexcept;
    [[nodiscard]]
    ValidationResult validateBarrier(void) const noexcept;

    InstructionOpcode    opcode_;
    std::vector<Operand> operands_;
    OperandLayout        layout_;
};

}
}

#endif
