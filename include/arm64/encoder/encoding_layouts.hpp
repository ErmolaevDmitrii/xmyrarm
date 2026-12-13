#ifndef ARM64_ENCODER_ENCODING_LAYOUTS_HPP
#define ARM64_ENCODER_ENCODING_LAYOUTS_HPP

#include "encoding_field.hpp"

namespace xmyrarm {
namespace arm64 {

struct AddSubImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x11000000u;

    using SF    = EncodingField<31, 1 >;
    using OP    = EncodingField<30, 1 >;
    using S     = EncodingField<29, 1 >;
    using SH    = EncodingField<22, 1 >;
    using IMM12 = EncodingField<10, 12>;
    using RN    = EncodingField< 5, 5 >;
    using RD    = EncodingField< 0, 5 >;

    bool          sf    {};
    bool          s     {};
    bool          op    {};
    bool          sh    {};
    std::uint16_t imm12 {};
    std::uint8_t  rn    {};
    std::uint8_t  rd    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            SF::encode(sf)       |
            OP::encode(op)       |
            S::encode(s)         |
            SH::encode(sh)       |
            IMM12::encode(imm12) |
            RN::encode(rn)       |
            RD::encode(rd);
    }
};

struct AddSubShiftedRegisterLayout {
    static constexpr std::uint32_t FixedBits =
        0x0B000000u;

    using SF    = EncodingField<31, 1 >;
    using OP    = EncodingField<30, 1 >;
    using S     = EncodingField<29, 1 >;
    using SHIFT = EncodingField<22, 2 >;
    using RM    = EncodingField<16, 5 >;
    using IMM6  = EncodingField<10, 6 >;
    using RN    = EncodingField< 5, 5 >;
    using RD    = EncodingField< 0, 5 >;

    bool          sf    {};
    bool          op    {};
    bool          s     {};
    std::uint8_t  shift {};
    std::uint8_t  rm    {};
    std::uint8_t  imm6  {};
    std::uint8_t  rn    {};
    std::uint8_t  rd    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            SF::encode(sf)       |
            OP::encode(op)       |
            S::encode(s)         |
            SHIFT::encode(shift) |
            RM::encode(rm)       |
            IMM6::encode(imm6)   |
            RN::encode(rn)       |
            RD::encode(rd);
    }
};

struct AddSubExtendedRegisterLayout {
    static constexpr std::uint32_t FixedBits =
        0x0B200000u;

    using SF     = EncodingField<31, 1 >;
    using OP     = EncodingField<30, 1 >;
    using S      = EncodingField<29, 1 >;
    using RM     = EncodingField<16, 5 >;
    using OPTION = EncodingField<13, 3 >;
    using IMM3   = EncodingField<10, 3 >;
    using RN     = EncodingField< 5, 5 >;
    using RD     = EncodingField< 0, 5 >;

    bool          sf     {};
    bool          s      {};
    bool          op     {};
    std::uint8_t  rm     {};
    std::uint8_t  option {};
    std::uint8_t  imm3   {};
    std::uint8_t  rn     {};
    std::uint8_t  rd     {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits              |
            SF::encode(sf)         |
            OP::encode(op)         |
            S::encode(s)           |
            RM::encode(rm)         |
            OPTION::encode(option) |
            IMM3::encode(imm3)     |
            RN::encode(rn)         |
            RD::encode(rd);
    }
};

}
}

#endif