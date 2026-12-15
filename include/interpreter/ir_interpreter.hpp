
#ifndef INTERPRETER_IR_INTERPRETER_HPP
#define INTERPRETER_IR_INTERPRETER_HPP

#include <cstdint>
#include <cstddef>
#include <expected>
#include <variant>
#include <type_traits>
#include <limits>

#include "../ir/ir_instruction.hpp"
#include "ir_execution_context.hpp"
#include "ir_execution_result.hpp"
#include "ir_execution_error.hpp"
#include "../ir/ir_basic_block.hpp"

namespace xmyrarm {
namespace interpreter {

using ir::IRGuestRegister;
using ir::IRType;
using ir::IRValue;
using ir::IRImmediate;
using ir::IROperand;
using ir::IRInstruction;
using ir::IRBasicBlock;

class IRInterpreter {
public:
    using ExecutionResult = std::expected<
        IRExecutionResult,
        IRExecutionError
    >;

    using OperationResult = std::expected<
        void,
        IRExecutionError
    >;

    using OperandResult = std::expected<
        std::uint64_t,
        IRExecutionError
    >;

    [[nodiscard]]
    ExecutionResult execute(
        const IRBasicBlock& block,
        IRExecutionContext& context
    ) const;

private:

    // Instruction dispatcher

    [[nodiscard]]
    ExecutionResult executeInstruction(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    // Instruction handlers

    [[nodiscard]]
    ExecutionResult executeReadRegister(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeWriteRegister(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeArithmetic(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeLogic(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeShift(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeCompare(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeBranch(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeJump(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeLoad(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeStore(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeSystem(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    [[nodiscard]]
    ExecutionResult executeBitManipulation(
        const IRInstruction& instruction,
        IRExecutionContext&  context
    ) const;

    // Guest register handling

    [[nodiscard]]
    OperandResult readGuestRegister(
        const IRGuestRegister&    reg,
        const IRExecutionContext& context
    ) const;

    [[nodiscard]]
    OperationResult writeGuestRegister(
        const IRGuestRegister& reg,
        std::uint64_t          value,
        IRExecutionContext&    context
    ) const;
};

}
}

#endif
