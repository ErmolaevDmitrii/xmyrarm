#include "runtime/interpreter_block_executor.hpp"

#include <utility>

namespace xmyrarm {
namespace runtime {

ExecutionResult
InterpreterBlockExecutor::step(CPUState& cpuState) {
    using E = ExecutionErrorCode;
    using interpreter::IRExecutionStatus;

    const auto guestPC = cpuState.getPC();
    auto block = cache_.find(guestPC);

    if (block == cache_.end()) {
        auto result = blockLifter_.build(guestPC, memory());
        if (!result) {
            return std::unexpected(ExecutionError{
                .code = E::BlockBuildingFailed,
                .guestPC = result.error().guestPC,
                .blockBuildError = result.error()
            });
        }

        block = cache_.try_emplace(guestPC, interpreter_.prepare(std::move(*result))).first;
    }

    interpreter::IRExecutionContext context(cpuState, memory(), values_);
    auto result = interpreter_.execute(block->second, context);
    if (!result) {
        return std::unexpected(ExecutionError{
            .code = E::InterpretationFailed,
            .guestPC = cpuState.getPC(),
            .interpretationError = result.error()
        });
    }

    switch (result->status) {
        case IRExecutionStatus::BlockCompleted:
        case IRExecutionStatus::ControlTransfer:
            return BlockExitReason::Continue;
        case IRExecutionStatus::SystemEvent:
            return BlockExitReason::Syscall;
        case IRExecutionStatus::Continue:
            break;
    }

    return std::unexpected(ExecutionError{
        .code = E::UnexpectedBlockExit,
        .guestPC = cpuState.getPC()
    });
}

}
}
