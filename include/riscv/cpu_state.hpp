#ifndef RISCV_CPU_STATE_HPP
#define RISCV_CPU_STATE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <expected>

#include "../cpu_state.hpp"

namespace xmyrarm {
namespace riscv {

enum class CsrAddress : uint32_t {
    FFLAGS = 0x001,
    FRM    = 0x002,
    FCSR   = 0x003
};

class RV32IM_ZbbCPUState final : public CPUState {
public:
    static constexpr std::size_t GPR_COUNT    = 32;
    static constexpr std::size_t GPR_REG_ZERO = 0;
    static constexpr std::size_t FPR_COUNT    = 32;

    [[nodiscard]]
    ReadRegisterResult
    readRegister(
        GuestRegisterId index
    ) const noexcept override {
        if (index >= GPR_COUNT) {
            return std::nullopt;
        }

        return index == GPR_REG_ZERO
            ? 0
            : storage_.gpr[index];
    }

    [[nodiscard]]
    WriteRegisterResult
    writeRegister(
        GuestRegisterId index,
        RegisterValue   value
    ) noexcept override {
        if (index >= GPR_COUNT) {
            return WriteRegisterResult::ERROR;
        }

        if (index != GPR_REG_ZERO) {
            storage_.gpr[index] =
                static_cast<std::uint32_t>(value);
        }

        return WriteRegisterResult::OK;
    }

    [[nodiscard]]
    std::size_t
    getRegisterCount(void) const noexcept override {
        return GPR_COUNT;
    }

    [[nodiscard]]
    std::optional<GuestRegisterInfo>
    getRegisterInfo(GuestRegisterId index) const noexcept override {
        if (index >= GPR_COUNT) {
            return std::nullopt;
        }

        return GuestRegisterInfo{32, index == GPR_REG_ZERO};
    }

    [[nodiscard]]
    std::optional<std::size_t>
    getRegisterOffset(
        GuestRegisterId index
    ) const noexcept override {
        if (index >= GPR_COUNT) {
            return std::nullopt;
        }

        return offsetof(Storage, gpr) +
               index * sizeof(std::uint32_t);
    }

    [[nodiscard]]
    RegisterValue
    getPC(void) const noexcept override {
        return storage_.pc;
    }

    void setPC(
        RegisterValue value
    ) noexcept override {
        storage_.pc = static_cast<std::uint32_t>(value);
    }

    [[nodiscard]]
    std::size_t
    getPCOffset(void) const noexcept override {
        return offsetof(Storage, pc);
    }

    [[nodiscard]]
    void*
    data(void) noexcept override {
        return &storage_;
    }

    [[nodiscard]]
    const void*
    data(void) const noexcept override {
        return &storage_;
    }

    [[nodiscard]]
    std::size_t getFloatRegisterCount() const noexcept override { return FPR_COUNT; }

    [[nodiscard]]
    std::optional<std::uint32_t> readFloatRegister(GuestRegisterId index) const noexcept override {
        if (index >= FPR_COUNT) {
            return std::nullopt;
        }
        return storage_.fpr[index];
    }

    [[nodiscard]]
    WriteRegisterResult writeFloatRegister(GuestRegisterId index, std::uint32_t bits) noexcept override {
        if (index >= FPR_COUNT) {
            return WriteRegisterResult::ERROR;
        }
        storage_.fpr[index] = bits;
        return WriteRegisterResult::OK;
    }

    [[nodiscard]]
    std::uint8_t readFloatRoundingMode() const noexcept override {
        return (storage_.fcsr >> 5) & 0x07u;
    }

    void accumulateFloatFlags(std::uint8_t flags) noexcept override {
        storage_.fcsr |= flags & 0x1fu;
    }

    [[nodiscard]]
    ReadCsrResult
    readCsr(const std::uint32_t& addr) const noexcept override {
        switch (addr)
        {
            case static_cast<std::uint32_t>
                (CsrAddress::FFLAGS):
                return storage_.fcsr & 0x1F;
            case static_cast<std::uint32_t>
                (CsrAddress::FRM):
                return readFloatRoundingMode();
            case static_cast<std::uint32_t>
                (CsrAddress::FCSR):
                return storage_.fcsr & 0xFF;
            default:
                return std::unexpected(
                    CsrAccessError::InvalidCsr
                );
        }
    }

    [[nodiscard]]
    WriteCsrResult
    writeCsr(
        const std::uint32_t& addr,
        const std::uint64_t& value
    ) noexcept override {
        switch (addr) {
            case static_cast<std::uint32_t>
                (CsrAddress::FRM):
                storage_.fcsr = (storage_.fcsr & ~0xE0u) |
                                ((value & 0x07u) << 5);
                break;
            case static_cast<std::uint32_t>
                (CsrAddress::FFLAGS):
                storage_.fcsr = (storage_.fcsr & ~0x1Fu) |
                                (value & 0x1Fu);
                break;
            case static_cast<std::uint32_t>
                (CsrAddress::FCSR):
                storage_.fcsr = value & 0xFFu;
                break;
            default:
                return std::unexpected(
                    CsrAccessError::InvalidCsr
                );
        }
        return {};
    }


private:
    struct Storage {
        std::uint32_t gpr[GPR_COUNT]{};
        std::uint32_t pc{};
        std::uint32_t fcsr{};
        std::uint32_t fpr[FPR_COUNT]{};
    };

    static_assert(std::is_standard_layout_v<Storage>);
    static_assert(std::is_trivially_copyable_v<Storage>);

    Storage storage_;
};

}
}

#endif
