
#ifndef INTERPRETER_IR_INTERPRETER_HPP
#define INTERPRETER_IR_INTERPRETER_HPP

#include <cstdint>
#include <cstddef>
#include <expected>
#include <variant>
#include <type_traits>
#include <limits>
#include <bit>
#include <optional>
#include <utility>
#include <vector>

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

class PreparedIRBlock;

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

    [[nodiscard]]
    PreparedIRBlock prepare(IRBasicBlock block) const;

    [[nodiscard]]
    ExecutionResult execute(
        const PreparedIRBlock& block,
        IRExecutionContext& context
    ) const;

private:
    friend class PreparedIRBlock;

    enum class ExecutionMode { Checked, Validate, Prepared };

    using InstructionHandler = ExecutionResult (IRInterpreter::*)(
        const IRInstruction&, IRExecutionContext*
    ) const;

    struct InstructionHandlers {
        InstructionHandler checked;
        InstructionHandler validate;
        InstructionHandler prepared;
    };

    static std::expected<InstructionHandlers, IRExecutionErrorCode>
    getHandlers(const IRInstruction& instruction);

    ExecutionResult executeBlock(
        const IRBasicBlock& block,
        IRExecutionContext& context
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeReadRegister(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeWriteRegister(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeArithmetic(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeLogic(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeShift(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeCompare(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeBranch(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeJump(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeLoad(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeStore(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeSystem(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeBitManipulation(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeCsrAccess(
        const IRInstruction& instruction,
        IRExecutionContext*  executionContext
    ) const;

    template<ExecutionMode Mode, typename FloatInstruction>
    ExecutionResult executeFloat(
        const IRInstruction& instruction,
        IRExecutionContext* executionContext
    ) const;

    template<ExecutionMode Mode>
    ExecutionResult executeBitcast(
        const IRInstruction& instruction,
        IRExecutionContext* executionContext
    ) const;
};

class PreparedIRBlock {
public:
    PreparedIRBlock(PreparedIRBlock&&) noexcept = default;
    PreparedIRBlock& operator=(PreparedIRBlock&&) noexcept = default;

private:
    friend class IRInterpreter;

    explicit PreparedIRBlock(IRBasicBlock block)
        : block_(std::move(block))
    {}

    struct Entry {
        const IRInstruction* instruction;
        IRInterpreter::InstructionHandler handler;
        std::uint64_t guestPC;
    };

    IRBasicBlock block_;
    std::optional<std::vector<Entry>> entries_;
};

}
}

#endif
