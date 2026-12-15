#include "runtime/execution_engine.hpp"

namespace xmyrarm {
namespace runtime {

ExecutionResult
ExecutionEngine::step(
    CPUState& cpuState
) {
    using E = ExecutionErrorCode;

    const std::uint64_t guestPC =
        cpuState.getPC();

    const TranslationBlock* block =
        cache_.find(guestPC);

    if (block == nullptr) {
        auto translationResult =
            translator_.translate(
                guestPC,
                memory_
            );

        if (!translationResult) {
            return std::unexpected(
                ExecutionError {
                    .code    = E::TranslationFailed,
                    .guestPC = guestPC,

                    .translationError = std::move(
                        translationResult.error()
                    )
                }
            );
        }

        const auto& translatedBlock =
            *translationResult;

        if (translatedBlock.getGuestStartPC() != guestPC ||
            translatedBlock.getGuestSize() == 0 ||
            translatedBlock.getHostSize() == 0 ||
            translatedBlock.getEntry() == nullptr) {

            return std::unexpected(
                ExecutionError {
                    .code    = E::InvalidTranslationBlock,
                    .guestPC = guestPC
                }
            );
        }

        block = &cache_.insert(
            std::move(*translationResult)
        );
    }

    return block->execute(
        cpuState,
        memory_.data()
    );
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
                        memory_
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