#include "runtime/jit_block_executor.hpp"

#include <utility>

namespace xmyrarm {
namespace runtime {

ExecutionResult
JITBlockExecutor::step(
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
                memory()
            );

        if (!translationResult) {
            return std::unexpected(
                ExecutionError {
                    .code    = E::TranslationFailed,
                    .guestPC = translationResult.error().guestPC,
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
        memory().data()
    );
}

}
}
