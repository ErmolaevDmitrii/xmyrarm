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
constexpr LogicalImmediateEncodingResult
encodeLogicalImmediate(
    std::uint64_t value,
    RegisterWidth width
) noexcept {
    unsigned bits = 0;

    switch(width) {
        case RegisterWidth::W:
            bits = 32;
            break;
        case RegisterWidth::X:
            bits = 64;
            break;
        default:
            return std::nullopt;
    }

    if (bits != 32 && bits != 64) {
        return std::nullopt;
    }

    const auto bitMask = [](unsigned size) -> std::uint64_t {
        return size == 64
            ? ~std::uint64_t{0}
            : (std::uint64_t{1} << size) - 1;
    };

    const auto mask = bitMask(bits);

    // Zero, all ones and out-of-range values are invalid.
    if (value > mask || value == 0 || value == mask) {
        return std::nullopt;
    }

    for (unsigned size = 2; size <= bits; size *= 2) {
        const auto elementMask = bitMask(size);
        const auto pattern = value & elementMask;

        std::uint64_t repeated = 0;

        for (unsigned i = 0; i < bits; i += size) {
            repeated |= pattern << i;
        }

        if (repeated != value) {
            continue;
        }

        const unsigned ones = std::popcount(pattern);

        if (ones == 0 || ones == size) {
            continue;
        }

        const auto base = bitMask(ones);

        for (unsigned r = 0; r < size; ++r) {
            const auto rotated = r == 0
                ? base
                : ((base >> r) | (base << (size - r)))
                    & elementMask;

            if (rotated != pattern) {
                continue;
            }

            return LogicalImmediateEncoding {
                .n    = size == 64,
                .immr = static_cast<std::uint8_t>(r),
                .imms = static_cast<std::uint8_t>(
                    (~(size - 1u) << 1u | (ones - 1u))
                    & 0x3Fu
                )
            };
        }
    }

    return std::nullopt;
}

}
}

#endif