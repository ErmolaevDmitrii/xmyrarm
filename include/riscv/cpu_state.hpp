#ifndef RISCV_CPU_STATE_HPP
#define RISCV_CPU_STATE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>

#include "../cpu_state.hpp"

namespace xmyrarm {
namespace riscv {

class RV32IM_ZbbCPUState final : public CPUState {
public:
    static constexpr std::size_t GPR_COUNT    = 32;
    static constexpr std::size_t GPR_REG_ZERO = 0;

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

private:
    struct Storage {
        std::uint32_t gpr[GPR_COUNT]{};
        std::uint32_t pc{};
    };

    static_assert(std::is_standard_layout_v<Storage>);
    static_assert(std::is_trivially_copyable_v<Storage>);

    Storage storage_;
};

}
}

#endif
