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

    GuestMemory(const GuestMemory&) = delete;
    GuestMemory& operator=(const GuestMemory&) = delete;

    GuestMemory(GuestMemory&&) = delete;
    GuestMemory& operator=(GuestMemory&&) = delete;

    [[nodiscard]]
    Result initialize();

    [[nodiscard]]
    Result mapRegion(
        std::uint64_t                 address,
        std::uint64_t                 size,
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

private:
    enum class AccessType : std::uint8_t {
        Read,
        Write,
        Execute
    };

    struct Region {
        std::uint64_t address;
        MemoryPermissions permissions;
        std::vector<std::uint8_t> bytes;
    };

    [[nodiscard]]
    static bool isValidRange(
        std::uint64_t address,
        std::uint64_t size
    ) noexcept;

    [[nodiscard]]
    std::expected<std::size_t, GuestMemoryError> findRegion(
        std::uint64_t address,
        std::size_t   size,
        AccessType    access
    ) const noexcept;

    bool initialized_ = false;
    std::vector<Region> regions_;
};

}
}

#endif
