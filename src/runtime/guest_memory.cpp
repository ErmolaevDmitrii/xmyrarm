#include "runtime/guest_memory.hpp"

#include <sys/mman.h>
#include <unistd.h>
#include <cstring>

namespace xmyrarm {
namespace runtime {

GuestMemory::~GuestMemory() {
    if (memory_ != nullptr) {
        munmap(memory_, mappedSize_);
    }
}


GuestMemory::Result
GuestMemory::initialize() {
    using E = GuestMemoryError;

    static_assert(sizeof(std::size_t) >= 8);

    if (memory_ != nullptr) {
        return std::unexpected(E::AlreadyInitialized);
    }

    const auto pageSize = sysconf(_SC_PAGESIZE);

    if (pageSize <= 0) {
        return std::unexpected(E::AllocationFailed);
    }

    pageSize_ = static_cast<std::size_t>(pageSize);

    // Reserve an additional inaccessible guard page.
    mappedSize_ = addressSpaceSize + pageSize_;

    void* memory = mmap(
        nullptr,
        mappedSize_,
        PROT_NONE,
        MAP_PRIVATE | MAP_ANON,
        -1,
        0
    );

    if (memory == MAP_FAILED) {
        mappedSize_ = 0;
        pageSize_   = 0;

        return std::unexpected(E::AllocationFailed);
    }

    memory_ = static_cast<std::uint8_t*>(memory);

    return {};
}


bool
GuestMemory::isValidRange(
    std::uint64_t address,
    std::size_t   size
) noexcept {
    return size != 0 &&
           address < addressSpaceSize &&
           size <= addressSpaceSize - address;
}


GuestMemory::Result
GuestMemory::mapRegion(
    std::uint64_t                 address,
    std::size_t                   size,
    MemoryPermissions             permissions,
    std::span<const std::uint8_t> initialData
) {
    using E = GuestMemoryError;

    if (memory_ == nullptr) {
        return std::unexpected(E::NotInitialized);
    }

    if (!isValidRange(address, size)) {
        return std::unexpected(E::InvalidRange);
    }

    if (initialData.size() > size) {
        return std::unexpected(E::InvalidInitialData);
    }

    const std::uint64_t regionEnd = address + size;


    // Check whether guest regions overlap.

    for (const auto& region : regions_) {
        const auto existingEnd =
            region.address + region.size;

        if (address < existingEnd &&
            region.address < regionEnd) {
            return std::unexpected(E::RegionOverlap);
        }
    }


    // mprotect requires page-aligned addresses.

    const std::uint64_t pageStart =
        address - address % pageSize_;

    const std::uint64_t pageEnd =
        ((regionEnd + pageSize_ - 1) / pageSize_) *
        pageSize_;

    const std::size_t pageLength =
        pageEnd - pageStart;


    // Register the logical memory region.

    regions_.push_back(
        GuestMemoryRegion {
            .address     = address,
            .size        = size,
            .permissions = permissions
        }
    );


    // Enable host access to the corresponding pages.
    // Guest instructions are data from the host's perspective.

    if (mprotect(
            memory_ + pageStart,
            pageLength,
            PROT_READ | PROT_WRITE
        ) != 0) {

        regions_.pop_back();

        return std::unexpected(E::MappingFailed);
    }


    // Copy initialized segment contents.

    if (!initialData.empty()) {
        std::memcpy(
            memory_ + address,
            initialData.data(),
            initialData.size()
        );
    }


    // Zero-initialize the remaining memory (e.g. BSS).

    const auto zeroSize =
        size - initialData.size();

    if (zeroSize != 0) {
        std::memset(
            memory_ + address + initialData.size(),
            0,
            zeroSize
        );
    }

    return {};
}


GuestMemory::Result
GuestMemory::validateAccess(
    std::uint64_t address,
    std::size_t   size,
    AccessType    access
) const noexcept {
    using E = GuestMemoryError;

    if (memory_ == nullptr) {
        return std::unexpected(E::NotInitialized);
    }

    if (!isValidRange(address, size)) {
        return std::unexpected(E::InvalidRange);
    }

    for (const auto& region : regions_) {
        if (address < region.address) {
            continue;
        }

        const auto offset = address - region.address;

        if (offset >= region.size ||
            size > region.size - offset) {
            continue;
        }

        bool allowed = false;

        switch (access) {
            case AccessType::Read:
                allowed = region.permissions.readable;
                break;

            case AccessType::Write:
                allowed = region.permissions.writable;
                break;

            case AccessType::Execute:
                allowed = region.permissions.executable;
                break;
        }

        if (!allowed) {
            return std::unexpected(E::PermissionDenied);
        }

        return {};
    }

    return std::unexpected(E::UnmappedAddress);
}


GuestMemory::ReadResult
GuestMemory::fetch(
    std::uint64_t address,
    std::size_t   size
) const {
    auto result = validateAccess(
        address,
        size,
        AccessType::Execute
    );

    if (!result) {
        return std::unexpected(result.error());
    }

    return std::span<const std::uint8_t> {
        memory_ + address,
        size
    };
}


GuestMemory::ReadResult
GuestMemory::read(
    std::uint64_t address,
    std::size_t   size
) const {
    auto result = validateAccess(
        address,
        size,
        AccessType::Read
    );

    if (!result) {
        return std::unexpected(result.error());
    }

    return std::span<const std::uint8_t> {
        memory_ + address,
        size
    };
}


GuestMemory::WriteResult
GuestMemory::write(
    std::uint64_t address,
    std::size_t   size
) {
    auto result = validateAccess(
        address,
        size,
        AccessType::Write
    );

    if (!result) {
        return std::unexpected(result.error());
    }

    return std::span<std::uint8_t> {
        memory_ + address,
        size
    };
}

}
}