#ifndef ARM64_ENCODER_ENCODER_IMMEDIATES_HPP
#define ARM64_ENCODER_ENCODER_IMMEDIATES_HPP

#include <bit>
#include <cstdint>
#include <optional>

#include "../instruction/instruction_operand.hpp"

namespace xmyrarm {
namespace arm64 {

struct LogicalImmediateEncoding {
    bool         n;
    std::uint8_t immr;
    std::uint8_t imms;
};

using LogicalImmediateEncodingResult =
    std::optional<LogicalImmediateEncoding>;

[[nodiscard]]
LogicalImmediateEncodingResult
encodeLogicalImmediate(
    std::uint64_t value,
    RegisterWidth width
) noexcept;

struct MoveWideImmediateEncoding {
    std::uint8_t  ops   {};
    std::uint8_t  hw    {};
    std::uint16_t imm16 {};
};

using MoveWideImmediateEncodingResult =
    std::optional<MoveWideImmediateEncoding>;

[[nodiscard]]
MoveWideImmediateEncodingResult
encodeMoveWideImmediate(
    std::uint64_t value,
    RegisterWidth width
) noexcept;

}
}

#endif
