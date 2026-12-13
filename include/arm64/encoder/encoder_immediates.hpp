#ifndef ARM64_ENCODER_ENCODER_IMMEDIATES_HPP
#define ARM64_ENCODER_ENCODER_IMMEDIATES_HPP

#include <bit>
#include <cstdint>
#include <optional>
#include <utility>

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
    unsigned bits = static_cast<unsigned>(width);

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

struct MoveWideImmediateEncoding {
    std::uint8_t  ops   {};
    std::uint8_t  hw    {};
    std::uint16_t imm16 {};
};

using MoveWideImmediateEncodingResult =
    std::optional<MoveWideImmediateEncoding>;

[[nodiscard]]
constexpr MoveWideImmediateEncodingResult
encodeMoveWideImmediate(
    std::uint64_t value,
    RegisterWidth width
) noexcept {
    const unsigned bits = static_cast<unsigned>(width);

    if (bits != 32 && bits != 64) {
        return std::nullopt;
    }

    const std::uint64_t mask = bits == 64
        ? ~std::uint64_t{0}
        : std::uint64_t{0xFFFFFFFF};

    if (value > mask) {
        return std::nullopt;
    }

    // Try MOVZ.
    for (unsigned shift = 0; shift < bits; shift += 16) {
        const std::uint64_t field =
            std::uint64_t{0xFFFF} << shift;

        if ((value & ~field) == 0) {
            return MoveWideImmediateEncoding {
                .ops   = 0b10,
                .hw    = static_cast<std::uint8_t>(shift / 16),
                .imm16 = static_cast<std::uint16_t>(value >> shift)
            };
        }
    }

    // Try MOVN.
    const std::uint64_t inverted = (~value) & mask;

    for (unsigned shift = 0; shift < bits; shift += 16) {
        const std::uint64_t field =
            std::uint64_t{0xFFFF} << shift;

        if ((inverted & ~field) == 0) {
            return MoveWideImmediateEncoding {
                .ops   = 0b00,
                .hw    = static_cast<std::uint8_t>(shift / 16),
                .imm16 = static_cast<std::uint16_t>(
                    inverted >> shift
                )
            };
        }
    }

    return std::nullopt;
}

template<typename T>
[[nodiscard]]
constexpr std::uint8_t
encodeMemoryExtension(T type) noexcept {
    // Support LSL if it is explicitly defined
    // in the extension enumeration.
    if constexpr (requires { T::LSL; }) {
        if (type == T::LSL) {
            return 0b011;
        }
    }

    switch (type) {
        case T::UXTW: return 0b010;
        case T::UXTX: return 0b011;
        case T::SXTW: return 0b110;
        case T::SXTX: return 0b111;
    }

    std::unreachable();
}

}
}

#endif