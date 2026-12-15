#ifndef RUNTIME_EXECUTION_ENGINE_HPP
#define RUNTIME_EXECUTION_ENGINE_HPP

#include <cstdint>
#include <expected>

#include "block_executor.hpp"
#include "syscall_handler.hpp"
#include "../cpu_state.hpp"

namespace xmyrarm {
namespace runtime {

using ProgramExecutionResult = std::expected<
    std::uint32_t,
    ExecutionError
>;

class ExecutionEngine final {
public:
    explicit ExecutionEngine(BlockExecutor& executor) noexcept
        : executor_(executor) {}

    [[nodiscard]]
    ExecutionResult step(
        CPUState& cpuState
    );

    [[nodiscard]]
    ExecutionResult run(
        CPUState& cpuState
    );

    [[nodiscard]]
    ProgramExecutionResult runProgram(
        CPUState& cpuState
    );

private:
    BlockExecutor& executor_;
    SyscallHandler syscallHandler_;
};

}
}

#endif
