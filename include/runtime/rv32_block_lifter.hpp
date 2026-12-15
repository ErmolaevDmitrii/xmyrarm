#ifndef RUNTIME_RV32_BLOCK_LIFTER_HPP
#define RUNTIME_RV32_BLOCK_LIFTER_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>

#include "guest_memory.hpp"
#include "../ir/ir_basic_block.hpp"
#include "../riscv/ir_lifter.hpp"
#include "../riscv/decoder.hpp"

namespace xmyrarm {
namespace runtime {

using xmyrarm::riscv::RV32IM_ZbbIRLifter;
using xmyrarm::riscv::RV32IM_ZbbDecoder;

enum class BlockBuildErrorCode : std::uint8_t {
    InvalidGuestPC,
    EmptyBlock,
    FetchFailed,
    DecodeFailed,
    LiftFailed
};

struct BlockBuildError {
    BlockBuildErrorCode        code;
    std::uint64_t              guestPC;
    std::optional<std::size_t> instructionIndex{};
};

using BlockBuildResult = std::expected<
    ir::IRBasicBlock,
    BlockBuildError
>;

class RV32BlockLifter {
public:
    static constexpr std::size_t instructionSize = 4;

    RV32BlockLifter(
        const RV32IM_ZbbDecoder& decoder,
        RV32IM_ZbbIRLifter&      irLifter
    ) noexcept
    : decoder_  ( decoder  ),
      irLifter_ ( irLifter )
    {}

    [[nodiscard]]
    BlockBuildResult build(
        std::uint64_t              guestPC,
        const GuestMemory&         memory,
        std::optional<std::size_t> instructionLimit = std::nullopt
    );

private:
    BlockBuildResult buildBlock(
        std::uint64_t              guestPC,
        const GuestMemory&         memory,
        std::optional<std::size_t> instructionLimit
    );

    const RV32IM_ZbbDecoder& decoder_;
    RV32IM_ZbbIRLifter&      irLifter_;
};

}
}

#endif
