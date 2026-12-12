#ifndef IR_RISCV_CPU_STATE_HPP
#define IR_RISCV_CPU_STATE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>

namespace xmyrarm {
namespace riscv {

struct RV32ICPUState {
    static constexpr std::size_t GPR_COUNT    = 32;
    static constexpr std::size_t GPR_REG_ZERO = 0;

    std::uint32_t gpr[GPR_COUNT]{};
    std::uint32_t pc{};


    using ReadRegisterResult = std::optional<std::uint32_t>;

    [[nodiscard]]
    ReadRegisterResult
    readRegister(std::uint8_t index) const noexcept {
        if (index >= GPR_COUNT) {
            return std::nullopt;
        }
        return index == GPR_REG_ZERO ? 0 : gpr[index];
    }

    enum class WriteRegisterResult {
        OK,
        ERROR
    };

    [[nodiscard]]
    WriteRegisterResult
    writeRegister(
        std::uint8_t  index,
        std::uint32_t value
    ) noexcept {
        if (index >= GPR_COUNT) {
            return WriteRegisterResult::ERROR;
        }

        if (index != GPR_REG_ZERO) {
            gpr[index] = value;
        }

        return WriteRegisterResult::OK;
    }

    [[nodiscard]]
    static constexpr std::optional<std::size_t>
    getRegisterOffset(std::uint8_t index) noexcept {
        if (index >= GPR_COUNT) {
            return std::nullopt;
        }

        return offsetof(RV32ICPUState, gpr) +
               index * sizeof(std::uint32_t);
    }

    [[nodiscard]]
    static constexpr std::size_t
    getPCOffset(void) noexcept {
        return offsetof(RV32ICPUState, pc);
    }
};

static_assert(std::is_standard_layout_v<RV32ICPUState>);
static_assert(std::is_trivially_copyable_v<RV32ICPUState>);

}
}

#endif