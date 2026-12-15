#ifndef ARM64_MACHINE_IR_INSTRUCTION_SELECTOR_HPP
#define ARM64_MACHINE_IR_INSTRUCTION_SELECTOR_HPP

#include <expected>
#include <unordered_map>

#include "../../machine_ir/machine_ir_block.hpp"
#include "../../machine_ir/instruction_selector.hpp"
#include "../../ir/ir_basic_block.hpp"
#include "../../ir/ir_instruction.hpp"
#include "../instruction.hpp"
#include "machine_ir_block.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64InstructionSelector final :
    public InstructionSelector {
public:
    using SelectionResult = std::expected<
        void,
        InstructionSelectionError
    >;

    using IRInstruction = ir::IRInstruction;
    using IROperand     = ir::IROperand;
    using IRType        = ir::IRType;

    [[nodiscard]]
    InstructionSelectionResult
    select(const ir::IRBasicBlock& block) override;

private:
    [[nodiscard]]
    SelectionResult
    selectArithmetics(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectLogical(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectShift(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult selectBitManipulation(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectReadRegister(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectWriteRegister(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectLoad(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectStore(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectBranch(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectJump(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectCompare(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    SelectionResult
    selectSystem(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block
    );

    using ConditionOperandSelectionResult = std::expected<
        ConditionOperand,
        InstructionSelectionError
    >;

    [[nodiscard]]
    ConditionOperandSelectionResult
    selectCondition(
        ir::CompareOp    condition,
        const IROperand& lhs,
        const IROperand& rhs
    ) const noexcept;

    using GuestBranchTargetOperandSelectionResult = std::expected<
        GuestBranchTargetOperand,
        InstructionSelectionError
    >;

    [[nodiscard]]
    GuestBranchTargetOperandSelectionResult
    selectBranchTarget(
        const IROperand&     operand,
        ARM64MachineIRBlock& block
    );

    using RegisterSelectionResult = std::expected<
        RegisterOperand,
        InstructionSelectionError
    >;
    using IRValueId = std::uint64_t;

    [[nodiscard]]
    bool hasSSAValue(
        const IRValueId& id
    ) const noexcept;

    [[nodiscard]]
    RegisterSelectionResult defineSSAValue(
        const ir::IRValue&   value,
        const RegisterWidth& width,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    RegisterSelectionResult resolveSSAValue(
        const ir::IRValue& value
    ) const;

    [[nodiscard]]
    RegisterSelectionResult selectDestination(
        const IROperand&     operand,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    RegisterSelectionResult selectSource(
        const IROperand&     operand,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    RegisterSelectionResult selectAddress(
        const IROperand&     operand,
        ARM64MachineIRBlock& block
    );

    void materializeImmediate(
        const ir::IRImmediate& immediate,
        const RegisterOperand& rd,
        ARM64MachineIRBlock&   block
    );

    [[nodiscard]]
    std::expected<RegisterWidth, InstructionSelectionError>
    selectRegisterWidth(
        const IRType& type
    ) const noexcept;

    struct SSAValue {
        RegisterOperand reg;
        unsigned        bits;
    };

    std::unordered_map<IRValueId, SSAValue> valueMap_;
};

}
}

#endif
