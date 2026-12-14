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

    using RegisterSelectionResult = std::expected<
        RegisterOperand,
        InstructionSelectionError
    >;

    [[nodiscard]]
    RegisterOperand createVirtualRegister(
        RegisterWidth width
    );

    [[nodiscard]]
    RegisterSelectionResult selectDestination(
        const IROperand& operand
    );

    [[nodiscard]]
    RegisterSelectionResult selectSource(
        const IROperand& operand,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    RegisterSelectionResult materializeImmediate(
        const std::uint64_t& value,
        const RegisterWidth& width,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    std::expected<RegisterWidth, InstructionSelectionError>
    selectRegisterWidth(
        const IRType& type
    ) const noexcept;

    using IRValueId = std::uint64_t;
    std::unordered_map<IRValueId, RegisterOperand> valueMap_;
};

}
}

#endif