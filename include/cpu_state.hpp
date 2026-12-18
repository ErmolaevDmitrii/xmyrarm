#ifndef CPU_STATE_HPP
#define CPU_STATE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <expected>

namespace xmyrarm {

using GuestRegisterId = std::uint64_t;

struct GuestRegisterInfo {
    unsigned bitWidth;
    bool readsAsZero;
};

enum class CsrAccessError {
    InvalidCsr,
    ReadOnly,
    AccessDenied
};

using ReadCsrResult = std::expected<
    std::uint64_t,
    CsrAccessError
>;

using WriteCsrResult = std::expected<
    void,
    CsrAccessError
>;

class CPUState {
public:
    using RegisterValue = std::uint64_t;

    using ReadRegisterResult =
        std::optional<RegisterValue>;

    enum class WriteRegisterResult {
        OK,
        ERROR
    };

    virtual ~CPUState() = default;

    [[nodiscard]]
    virtual ReadRegisterResult readRegister(
        GuestRegisterId index
    ) const noexcept = 0;

    [[nodiscard]]
    virtual WriteRegisterResult writeRegister(
        GuestRegisterId index,
        RegisterValue   value
    ) noexcept = 0;

    [[nodiscard]]
    virtual std::size_t
    getRegisterCount() const noexcept = 0;

    [[nodiscard]]
    virtual std::optional<GuestRegisterInfo>
    getRegisterInfo(GuestRegisterId index) const noexcept = 0;

    [[nodiscard]]
    virtual std::optional<std::size_t>
    getRegisterOffset(
        GuestRegisterId index
    ) const noexcept = 0;

    [[nodiscard]]
    virtual RegisterValue
    getPC() const noexcept = 0;

    virtual void setPC(
        RegisterValue value
    ) noexcept = 0;

    [[nodiscard]]
    virtual std::size_t
    getPCOffset() const noexcept = 0;

    [[nodiscard]]
    virtual void* data() noexcept = 0;

    [[nodiscard]]
    virtual const void* data() const noexcept = 0;

    [[nodiscard]]
    virtual std::size_t getFloatRegisterCount() const noexcept { return 0; }

    [[nodiscard]]
    virtual std::optional<std::uint32_t> readFloatRegister(GuestRegisterId) const noexcept {
        return std::nullopt;
    }

    [[nodiscard]]
    virtual WriteRegisterResult writeFloatRegister(GuestRegisterId, std::uint32_t) noexcept {
        return WriteRegisterResult::ERROR;
    }

    [[nodiscard]]
    virtual std::uint8_t readFloatRoundingMode() const noexcept { return 0; }

    virtual void accumulateFloatFlags(std::uint8_t) noexcept {}

    [[nodiscard]]
    virtual ReadCsrResult
    readCsr(const std::uint32_t& addr) const noexcept = 0;

    [[nodiscard]]
    virtual WriteCsrResult
    writeCsr(
        const std::uint32_t& addr,
        const std::uint64_t& value
    ) noexcept = 0;
};

}

#endif
