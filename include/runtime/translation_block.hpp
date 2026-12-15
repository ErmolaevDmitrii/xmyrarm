#ifndef RUNTIME_TRANSLATION_BLOCK_HPP
#define RUNTIME_TRANSLATION_BLOCK_HPP

#include <cstddef>
#include <cstdint>

#include "block_exit_reason.hpp"
#include "../cpu_state.hpp"

namespace xmyrarm {
namespace runtime {

using TranslationBlockEntry = BlockExitReason (*)(
    void*         cpuState,
    std::uint8_t* guestMemory
);

class TranslationBlock final {
public:
    TranslationBlock(
        std::uint64_t         guestStartPC,
        std::size_t           guestSize,
        std::size_t           hostSize,
        TranslationBlockEntry entry
    ) : guestStartPC_ ( guestStartPC ),
        guestSize_    ( guestSize    ),
        hostSize_     ( hostSize     ),
        entry_        ( entry        )
    {}

    [[nodiscard]]
    std::uint64_t getGuestStartPC(void) const noexcept {
        return guestStartPC_;
    }

    [[nodiscard]]
    std::size_t getGuestSize(void) const noexcept {
        return guestSize_;
    }

    [[nodiscard]]
    std::size_t getHostSize(void) const noexcept {
        return hostSize_;
    }

    [[nodiscard]]
    TranslationBlockEntry getEntry(void) const noexcept {
        return entry_;
    }

    [[nodiscard]]
    BlockExitReason execute(
        CPUState&     cpu_state,
        std::uint8_t* guestMemory
    ) const {
        return entry_(
            cpu_state.data(),
            guestMemory
        );
    }

private:
    std::uint64_t         guestStartPC_;
    std::size_t           guestSize_;
    std::size_t           hostSize_;
    TranslationBlockEntry entry_;
};

}
}

#endif