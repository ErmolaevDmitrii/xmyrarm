#ifndef RUNTIME_TRANSLATION_CACHE_HPP
#define RUNTIME_TRANSLATION_CACHE_HPP

#include <unordered_map>
#include <cstdint>

#include "translation_block.hpp"

namespace xmyrarm {
namespace runtime {

class TranslationCache {
public:
    [[nodiscard]]
    const TranslationBlock* find(
        std::uint64_t guestStartPC
    ) const noexcept {
        const auto it = blocks_.find(guestStartPC);

        if (it == blocks_.end()) {
            return nullptr;
        }

        return &it->second;
    }

    const TranslationBlock& insert(
        TranslationBlock block
    ) {
        const auto address = block.getGuestStartPC();

        return blocks_.try_emplace(
            address,
            block
        ).first->second;
    }

    void clear() noexcept {
        blocks_.clear();
    }

    [[nodiscard]]
    std::size_t size() const noexcept {
        return blocks_.size();
    }

private:
    std::unordered_map<
        std::uint64_t,
        TranslationBlock
    > blocks_;
};

}
}

#endif