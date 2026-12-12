#include "macos/memory_allocator.hpp"

namespace xmyrarm {
namespace macos {

void* MacOSMemoryAllocator::allocateJitMemoryRegion(const std::size_t& size) {
    const long pageSize = sysconf(_SC_PAGE_SIZE);

    if (pageSize < 0) {
        return nullptr;
    }

    if (size % pageSize != 0) {
        return nullptr;
    }

    void *ptr = mmap(
        nullptr,
        size,
        PROT_READ | PROT_WRITE | PROT_EXEC,
        MAP_ANONYMOUS | MAP_PRIVATE | MAP_JIT,
        -1,
        0
    );

    if (ptr == MAP_FAILED) {
        return nullptr;
    }

    return ptr;
}

CodeRegionResult
MacOSMemoryAllocator::store(
    std::span<const std::uint8_t> bytes,
    std::size_t                   alignment
) {
    if (memory_ == nullptr) {
        return std::unexpected(
            MemoryError::AllocationFailed
        );
    }

    if (bytes.empty()) {
        return std::unexpected(
            MemoryError::EmptyCode
        );
    }

    if (offset_ > capacity_) {
        return std::unexpected(
            MemoryError::OutOfMemory
        );
    }

    std::uint8_t* memory =
        static_cast<std::uint8_t*>(memory_);

    std::uintptr_t addr =
        reinterpret_cast<std::uintptr_t>(memory + offset_);

    std::size_t alignOffset = 0;

    if (alignment != 0) {
        alignOffset = (alignment - addr % alignment) % alignment;
    }

    std::size_t remaining = capacity_ - offset_;

    if (alignOffset > remaining ||
        bytes.size_bytes() > remaining - alignOffset) {
        return std::unexpected(
            MemoryError::OutOfMemory
        );
    }

    void* nextBlockStart = memory + offset_ + alignOffset;

    pthread_jit_write_protect_np(0);

    std::memcpy(
        nextBlockStart,
        bytes.data(),
        bytes.size_bytes()
    );

    pthread_jit_write_protect_np(1);

    sys_icache_invalidate(
        nextBlockStart,
        bytes.size_bytes()
    );

    offset_ += alignOffset + bytes.size_bytes();

    return CodeRegion{
        .addr = nextBlockStart,
        .size = bytes.size_bytes()
    };
}

MacOSMemoryAllocator::~MacOSMemoryAllocator() {
    if (memory_ != nullptr) {
        munmap(
            memory_,
            capacity_
        );
    }
}

}
}
