#include "runtime/guest_memory.hpp"

#include <algorithm>
#include <new>
#include <stdexcept>
#include <utility>

namespace xmyrarm::runtime {

GuestMemory::Result
GuestMemory::initialize() {
    if (initialized_) {
        return std::unexpected(GuestMemoryError::AlreadyInitialized);
    }

    initialized_ = true;
    return {};
}

bool
GuestMemory::isValidRange(std::uint64_t address, std::uint64_t size) noexcept {
    return size != 0 && address < addressSpaceSize && size <= addressSpaceSize - address;
}

GuestMemory::Result
GuestMemory::mapRegion(
    std::uint64_t address,
    std::uint64_t size,
    MemoryPermissions permissions,
    std::span<const std::uint8_t> initialData
) {
    using E = GuestMemoryError;
    if (!initialized_) {
        return std::unexpected(E::NotInitialized);
    }
    if (!isValidRange(address, size)) {
        return std::unexpected(E::InvalidRange);
    }
    if (initialData.size() > size) {
        return std::unexpected(E::InvalidInitialData);
    }

    const auto end = address + size;
    for (const auto& region : regions_) {
        if (address < region.address + region.bytes.size() && region.address < end) {
            return std::unexpected(E::RegionOverlap);
        }
    }

    Region region{.address = address, .permissions = permissions, .bytes = {}};
    if (size > region.bytes.max_size()) {
        return std::unexpected(E::AllocationFailed);
    }

    try {
        region.bytes.resize(static_cast<std::size_t>(size));
        std::copy(initialData.begin(), initialData.end(), region.bytes.begin());
        regions_.push_back(std::move(region));
    } catch (const std::bad_alloc&) {
        return std::unexpected(E::AllocationFailed);
    } catch (const std::length_error&) {
        return std::unexpected(E::AllocationFailed);
    }
    return {};
}

std::expected<std::size_t, GuestMemoryError>
GuestMemory::findRegion(std::uint64_t address, std::size_t size, AccessType access) const noexcept {
    using E = GuestMemoryError;
    if (!initialized_) {
        return std::unexpected(E::NotInitialized);
    }
    if (!isValidRange(address, size)) {
        return std::unexpected(E::InvalidRange);
    }

    for (std::size_t index = 0; index < regions_.size(); ++index) {
        const auto& region = regions_[index];
        if (address < region.address || address + size > region.address + region.bytes.size()) {
            continue;
        }

        const auto& permissions = region.permissions;
        const bool allowed = (access == AccessType::Read && permissions.readable) ||
                             (access == AccessType::Write && permissions.writable) ||
                             (access == AccessType::Execute && permissions.executable);
        if (!allowed) {
            return std::unexpected(E::PermissionDenied);
        }
        return index;
    }
    return std::unexpected(E::UnmappedAddress);
}

GuestMemory::ReadResult
GuestMemory::fetch(std::uint64_t address, std::size_t size) const {
    const auto index = findRegion(address, size, AccessType::Execute);
    if (!index) {
        return std::unexpected(index.error());
    }
    const auto& region = regions_[*index];
    return std::span{region.bytes}.subspan(static_cast<std::size_t>(address - region.address), size);
}

GuestMemory::ReadResult
GuestMemory::read(std::uint64_t address, std::size_t size) const {
    const auto index = findRegion(address, size, AccessType::Read);
    if (!index) {
        return std::unexpected(index.error());
    }
    const auto& region = regions_[*index];
    return std::span{region.bytes}.subspan(static_cast<std::size_t>(address - region.address), size);
}

GuestMemory::WriteResult
GuestMemory::write(std::uint64_t address, std::size_t size) {
    const auto index = findRegion(address, size, AccessType::Write);
    if (!index) {
        return std::unexpected(index.error());
    }
    auto& region = regions_[*index];
    return std::span{region.bytes}.subspan(static_cast<std::size_t>(address - region.address), size);
}

}
