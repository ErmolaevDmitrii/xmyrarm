#ifndef RUNTIME_MEMORY_ALLOCATOR
#define RUNTIME_MEMORY_ALLOCATOR

#include <cstddef>
#include <cstdint>
#include <span>
#include <expected>

namespace xmyrarm {
namespace runtime {

enum class MemoryError {
    AllocationFailed,
    OutOfMemory,
    InvalidAlignment,
    EmptyCode
};

struct CodeRegion {
    const void* addr;
    std::size_t size;
};

using CodeRegionResult = std::expected<
    CodeRegion,
    MemoryError
>;

class MemoryAllocator {
public:
    virtual ~MemoryAllocator() = default;

    [[nodiscard]]
    virtual CodeRegionResult
    store (
        std::span<const uint8_t> bytes,
        std::size_t              alignment
    ) = 0;

    [[nodiscard]]
    virtual std::size_t getCapacity() const noexcept = 0;

    [[nodiscard]]
    virtual std::size_t getUsedSize() const noexcept = 0;
};

}
}

#endif