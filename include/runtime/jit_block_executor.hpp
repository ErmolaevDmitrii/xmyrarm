#ifndef RUNTIME_JIT_BLOCK_EXECUTOR_HPP
#define RUNTIME_JIT_BLOCK_EXECUTOR_HPP

#include "block_executor.hpp"
#include "translation_cache.hpp"
#include "translator.hpp"

namespace xmyrarm {
namespace runtime {

class JITBlockExecutor final : public BlockExecutor {
public:
    JITBlockExecutor(
        Translator&  translator,
        GuestMemory& memory
    ) noexcept : BlockExecutor(memory), translator_(translator) {}

    [[nodiscard]]
    ExecutionResult step(CPUState& cpuState) override;

    [[nodiscard]]
    const TranslationCache& getCache() const noexcept {
        return cache_;
    }

private:
    Translator&      translator_;
    TranslationCache cache_;
};

}
}

#endif
