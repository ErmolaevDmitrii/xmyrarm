#ifndef MACOS_MEMORY_ALLOCATOR_HPP
#define MACOS_MEMORY_ALLOCATOR_HPP

#include <unistd.h>
#include <pthread.h>
#include <sys/mman.h>
#include <cstdint>
#include <libkern/OSCacheControl.h>
#include <cstring>
#include <span>

#include "../runtime/memory_allocator.hpp"

namespace xmyrarm {
namespace macos {

using xmyrarm::runtime::MemoryAllocator;
using xmyrarm::runtime::MemoryError;
using xmyrarm::runtime::CodeRegionResult;
using xmyrarm::runtime::CodeRegion;

class MacOSMemoryAllocator final : public MemoryAllocator {
public:
    MacOSMemoryAllocator(
        std::size_t capacity
    ) : memory_   ( allocateJitMemoryRegion(capacity) ),
        capacity_ ( memory_ == nullptr ? 0 : capacity ),
        offset_   ( 0                                 )
    {}

    MacOSMemoryAllocator(const MacOSMemoryAllocator&) = delete;
    MacOSMemoryAllocator& operator=(
        const MacOSMemoryAllocator&
    ) = delete;

    CodeRegionResult store (
        std::span<const uint8_t> bytes,
        std::size_t              alignment
    ) override;

    std::size_t getCapacity() const noexcept override {
        return capacity_;
    }

    std::size_t getUsedSize() const noexcept override {
        return offset_;
    }

    ~MacOSMemoryAllocator();
private:
    static void* allocateJitMemoryRegion(const std::size_t& size);

    void*       memory_;
    std::size_t capacity_;
    std::size_t offset_;
};

}
}

#endif