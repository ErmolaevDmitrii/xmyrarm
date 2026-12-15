#include "runtime/execution_engine.hpp"

#include <utility>

namespace xmyrarm {
namespace runtime {

ExecutionResult
ExecutionEngine::step(
    CPUState& cpuState
) {
    return executor_.step(cpuState);
}

ExecutionResult
ExecutionEngine::run(
    CPUState& cpuState
) {
    while (true) {
        auto result = step(cpuState);

        if (!result) {
            return std::unexpected(
                std::move(result.error())
            );
        }

        if (*result != BlockExitReason::Continue) {
            return *result;
        }
    }
}

ProgramExecutionResult
ExecutionEngine::runProgram(
    CPUState& cpuState
) {
    using E = ExecutionErrorCode;

    while (true) {
        auto result = run(cpuState);

        if (!result) {
            return std::unexpected(
                std::move(result.error())
            );
        }

        switch (*result) {

            case BlockExitReason::Syscall: {
                auto syscallResult =
                    syscallHandler_.handle(
                        cpuState,
                        executor_.memory()
                    );

                if (syscallResult.has_value()) {
                    return *syscallResult;
                }

                break;
            }

            default:
                return std::unexpected(
                    ExecutionError {
                        .code    = E::UnexpectedBlockExit,
                        .guestPC = cpuState.getPC()
                    }
                );
        }
    }
}

}
}
