#ifndef RUNTIME_EXECUTION_ENGINE_HPP
#define RUNTIME_EXECUTION_ENGINE_HPP

#include <cstdint>
#include <expected>
#include <optional>
#include <utility>

#include "translation_cache.hpp"
#include "translator.hpp"
#include "guest_memory.hpp"
#include "syscall_handler.hpp"
#include "../cpu_state.hpp"

namespace xmyrarm {
namespace runtime {

enum class ExecutionErrorCode : std::uint8_t {
    TranslationFailed,
    InvalidTranslationBlock,
    UnexpectedBlockExit
};

struct ExecutionError {
    ExecutionErrorCode code;

    std::uint64_t guestPC{};

    std::optional<TranslationError> translationError{};
};

using ExecutionResult = std::expected<
    BlockExitReason,
    ExecutionError
>;

using ProgramExecutionResult = std::expected<
    std::uint32_t,
    ExecutionError
>;

class ExecutionEngine final {
public:
    explicit ExecutionEngine(
        Translator&  translator,
        GuestMemory& memory
    ) noexcept :
        translator_( translator ),
        memory_    ( memory     )
    {}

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

    [[nodiscard]]
    const TranslationCache& getCache(void) const noexcept {
        return cache_;
    }

private:
    Translator&      translator_;
    GuestMemory&     memory_;
    TranslationCache cache_;
    SyscallHandler   syscallHandler_;
};

}
}

#endif