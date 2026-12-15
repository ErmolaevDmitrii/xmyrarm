#ifndef RUNTIME_BLOCK_EXECUTOR_HPP
#define RUNTIME_BLOCK_EXECUTOR_HPP

#include <cstdint>
#include <expected>
#include <optional>

#include "block_exit_reason.hpp"
#include "guest_memory.hpp"
#include "translation_error.hpp"
#include "../cpu_state.hpp"
#include "../interpreter/ir_execution_error.hpp"

namespace xmyrarm {
namespace runtime {

enum class ExecutionErrorCode : std::uint8_t {
    TranslationFailed,
    InvalidTranslationBlock,
    UnexpectedBlockExit,
    BlockBuildingFailed,
    InterpretationFailed
};

struct ExecutionError {
    ExecutionErrorCode code;
    std::uint64_t guestPC{};
    std::optional<TranslationError> translationError{};
    std::optional<BlockBuildError> blockBuildError{};
    std::optional<interpreter::IRExecutionError> interpretationError{};
};

using ExecutionResult = std::expected<
    BlockExitReason,
    ExecutionError
>;

class BlockExecutor {
public:
    virtual ~BlockExecutor() = default;

    [[nodiscard]]
    virtual ExecutionResult step(CPUState& cpuState) = 0;

    [[nodiscard]]
    GuestMemory& memory() noexcept {
        return memory_;
    }

protected:
    // The executor's block cache belongs to this guest address space.
    explicit BlockExecutor(GuestMemory& memory) noexcept : memory_(memory) {}

private:
    GuestMemory& memory_;
};

}
}

#endif
