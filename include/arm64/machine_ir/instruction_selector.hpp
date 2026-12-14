#ifndef ARM64_MACHINE_IR_INSTRUCTION_SELECTOR_HPP
#define ARM64_MACHINE_IR_INSTRUCTION_SELECTOR_HPP

#include <expected>
#include <unordered_map>
#include <utility>

#include "../../machine_ir/machine_ir_block.hpp"
#include "../../machine_ir/instruction_selector.hpp"
#include "../../ir/ir_basic_block.hpp"
#include "../../ir/ir_instruction.hpp"
#include "../instruction.hpp"
#include "machine_ir_block.hpp"
#include "../../cpu_state.hpp"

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
    select(
        const ir::IRBasicBlock& block,
        const CPUState&         cpuState
    ) override;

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
        ARM64MachineIRBlock& block,
        const CPUState&      cpuState
    );

    [[nodiscard]]
    SelectionResult
    selectWriteRegister(
        const IRInstruction& instruction,
        ARM64MachineIRBlock& block,
        const CPUState&      cpuState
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

    using MemorySelectionResult = std::expected<
        MemoryOperand,
        InstructionSelectionError
    >;

    [[nodiscard]]
    MemorySelectionResult
    createGuestRegisterMemoryOperand(
        const GuestRegisterId& registerId,
        const CPUState&        cpuState
    ) const noexcept;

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
        const IRValueId&     id,
        const RegisterWidth& width,
        ARM64MachineIRBlock& block
    );

    [[nodiscard]]
    RegisterSelectionResult resolveSSAValue(
        const IRValueId& id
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

    std::unordered_map<IRValueId, RegisterOperand> valueMap_;
};

}
}

#endif