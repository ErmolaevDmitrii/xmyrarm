#ifndef RUNTIME_GUEST_MEMORY_HPP
#define RUNTIME_GUEST_MEMORY_HPP

#include <cstdint>
#include <cstddef>
#include <expected>
#include <span>
#include <vector>

namespace xmyrarm {
namespace runtime {

enum class GuestMemoryError : std::uint8_t {
    NotInitialized,
    AlreadyInitialized,
    AllocationFailed,
    MappingFailed,
    InvalidRange,
    InvalidInitialData,
    RegionOverlap,
    UnmappedAddress,
    PermissionDenied
};

struct MemoryPermissions {
    bool readable   = false;
    bool writable   = false;
    bool executable = false;
};

struct GuestMemoryRegion {
    std::uint64_t     address;
    std::size_t       size;
    MemoryPermissions permissions;
};

class GuestMemory {
public:
    static constexpr std::uint64_t addressSpaceSize =
        1ULL << 32;

    using Result = std::expected<
        void,
        GuestMemoryError
    >;

    using ReadResult = std::expected<
        std::span<const std::uint8_t>,
        GuestMemoryError
    >;

    using WriteResult = std::expected<
        std::span<std::uint8_t>,
        GuestMemoryError
    >;

    GuestMemory() = default;
    ~GuestMemory();

    GuestMemory(const GuestMemory&) = delete;
    GuestMemory& operator=(const GuestMemory&) = delete;

    GuestMemory(GuestMemory&&) = delete;
    GuestMemory& operator=(GuestMemory&&) = delete;

    [[nodiscard]]
    Result initialize();

    [[nodiscard]]
    Result mapRegion(
        std::uint64_t                 address,
        std::size_t                   size,
        MemoryPermissions             permissions,
        std::span<const std::uint8_t> initialData = {}
    );

    [[nodiscard]]
    ReadResult fetch(
        std::uint64_t address,
        std::size_t   size
    ) const;

    [[nodiscard]]
    ReadResult read(
        std::uint64_t address,
        std::size_t   size
    ) const;

    [[nodiscard]]
    WriteResult write(
        std::uint64_t address,
        std::size_t   size
    );

    [[nodiscard]]
    std::uint8_t* data() noexcept {
        return memory_;
    }

    [[nodiscard]]
    const std::uint8_t* data() const noexcept {
        return memory_;
    }

private:
    enum class AccessType : std::uint8_t {
        Read,
        Write,
        Execute
    };

    [[nodiscard]]
    static bool isValidRange(
        std::uint64_t address,
        std::size_t   size
    ) noexcept;

    [[nodiscard]]
    Result validateAccess(
        std::uint64_t address,
        std::size_t   size,
        AccessType    access
    ) const noexcept;

private:
    std::uint8_t* memory_     = nullptr;
    std::size_t   pageSize_   = 0;
    std::size_t   mappedSize_ = 0;

    std::vector<GuestMemoryRegion> regions_;
};

}
}

#endif