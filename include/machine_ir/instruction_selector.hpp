#ifndef MACHINE_IR_INSTRUCTION_SELECTOR_HPP
#define MACHINE_IR_INSTRUCTION_SELECTOR_HPP

#include <expected>
#include <memory>

#include "machine_ir_block.hpp"
#include "../cpu_state.hpp"
#include "../ir/ir_basic_block.hpp"

namespace xmyrarm {

enum class InstructionSelectionError {
    UnsupportedInstruction,
    UnsupportedType,
    UnsupportedOperation,
    InvalidOperand,
    InvalidImmediate,
    InvalidOperandWidth,
    InvalidOperandsLayout,
    DuplicateSSAValue,
    UndefinedVirtualRegister,
    UndefinedSSAValue,
};

using InstructionSelectionResult = std::expected<
    std::unique_ptr<MachineIRBlock>,
    InstructionSelectionError
>;

class InstructionSelector {
public:
    virtual ~InstructionSelector() = default;

    [[nodiscard]]
    virtual InstructionSelectionResult
    select(
        const ir::IRBasicBlock& block,
        const CPUState&         cpuState
    ) = 0;
};

}

#endif