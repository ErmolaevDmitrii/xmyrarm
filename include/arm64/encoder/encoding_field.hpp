#ifndef ARM64_ENCODER_ENCODING_FIELD_HPP
#define ARM64_ENCODER_ENCODING_FIELD_HPP

#include <cassert>
#include <cstdint>

namespace xmyrarm {
namespace arm64 {

template<unsigned Offset, unsigned Width>
struct EncodingField {
    static_assert(Width > 0 && Width <= 32);
    static_assert(Offset < 32);
    static_assert(Offset + Width <= 32);

    static constexpr std::uint32_t ValueMask =
        static_cast<std::uint32_t>(
            (std::uint64_t{1} << Width) - 1
        );

    static constexpr std::uint32_t FieldMask =
        ValueMask << Offset;

    [[nodiscard]]
    static constexpr bool fits(
        std::uint32_t value
    ) noexcept {
        return value <= ValueMask;
    }

    [[nodiscard]]
    static constexpr std::uint32_t encode(
        std::uint32_t value
    ) noexcept {
        assert(fits(value));
        return value << Offset;
    }

    [[nodiscard]]
    static constexpr std::uint32_t decode(
        std::uint32_t word
    ) noexcept {
        return (word >> Offset) & ValueMask;
    }
};

}
}

#endif