#ifndef ARM64_ENCODER_ENCODING_LAYOUTS_HPP
#define ARM64_ENCODER_ENCODING_LAYOUTS_HPP

#include "encoding_field.hpp"

namespace xmyrarm {
namespace arm64 {

struct MultiplyDivideLayout {
    std::uint32_t fixedBits;
    std::uint8_t rm;
    std::uint8_t ra;
    std::uint8_t rn;
    std::uint8_t rd;

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return fixedBits                        |
               EncodingField<16, 5>::encode(rm) |
               EncodingField<10, 5>::encode(ra) |
               EncodingField<5, 5>::encode(rn)  |
               EncodingField<0, 5>::encode(rd);
    }
};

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

struct LogicalImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x12000000u;

    using SF   = EncodingField<31, 1 >;
    using OPC  = EncodingField<29, 2 >;
    using N    = EncodingField<22, 1 >;
    using IMMR = EncodingField<16, 6 >;
    using IMMS = EncodingField<10, 6 >;
    using RN   = EncodingField< 5, 5 >;
    using RD   = EncodingField< 0, 5 >;

    bool          sf   {};
    std::uint8_t  ops  {};
    bool          n    {};
    std::uint8_t  immr {};
    std::uint8_t  imms {};
    std::uint8_t  rn   {};
    std::uint8_t  rd   {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits         |
            SF::encode(sf)     |
            OPC::encode(ops)   |
            N::encode(n)       |
            IMMR::encode(immr) |
            IMMS::encode(imms) |
            RN::encode(rn)     |
            RD::encode(rd);
    }
};

struct LogicalShiftedRegisterLayout {
    static constexpr std::uint32_t FixedBits =
        0x0A000000u;

    using SF    = EncodingField<31, 1 >;
    using OPC   = EncodingField<29, 2 >;
    using SHIFT = EncodingField<22, 2 >;
    using N     = EncodingField<21, 1 >;
    using RM    = EncodingField<16, 5 >;
    using IMM6  = EncodingField<10, 6 >;
    using RN    = EncodingField< 5, 5 >;
    using RD    = EncodingField< 0, 5 >;

    bool          sf    {};
    std::uint8_t  ops   {};
    std::uint8_t  shift {};
    bool          n     {};
    std::uint8_t  rm    {};
    std::uint8_t  imm6  {};
    std::uint8_t  rn    {};
    std::uint8_t  rd    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            SF::encode(sf)       |
            OPC::encode(ops)     |
            SHIFT::encode(shift) |
            N::encode(n)         |
            RM::encode(rm)       |
            IMM6::encode(imm6)   |
            RN::encode(rn)       |
            RD::encode(rd);
    }
};

struct MoveWideImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x12800000u;

    using SF    = EncodingField<31, 1 >;
    using OPC   = EncodingField<29, 2 >;
    using HW    = EncodingField<21, 2 >;
    using IMM16 = EncodingField< 5, 16>;
    using RD    = EncodingField< 0, 5 >;

    bool          sf    {};
    std::uint8_t  ops   {};
    std::uint8_t  hw    {};
    std::uint16_t imm16 {};
    std::uint8_t  rd    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            SF::encode(sf)       |
            OPC::encode(ops)     |
            HW::encode(hw)       |
            IMM16::encode(imm16) |
            RD::encode(rd);
    }
};

struct ShiftImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x13000000u;

    using SF    = EncodingField<31, 1 >;
    using OPC   = EncodingField<29, 2 >;
    using N     = EncodingField<22, 1 >;
    using IMMR  = EncodingField<16, 6 >;
    using IMMS  = EncodingField<10, 6 >;
    using RN    = EncodingField< 5, 5 >;
    using RD    = EncodingField< 0, 5 >;

    bool         sf   {};
    std::uint8_t ops  {};
    bool         n    {};
    std::uint8_t immr {};
    std::uint8_t imms {};
    std::uint8_t rn   {};
    std::uint8_t rd   {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits          |
            SF::encode(sf)     |
            OPC::encode(ops)   |
            N::encode(n)       |
            IMMR::encode(immr) |
            IMMS::encode(imms) |
            RN::encode(rn)     |
            RD::encode(rd);
    }
};

struct ShiftRegisterOperandLayout {
    static constexpr std::uint32_t FixedBits =
        0x1AC00000u;

    using SF     = EncodingField<31, 1 >;
    using RM     = EncodingField<16, 5 >;
    using OPCODE = EncodingField<10, 6 >;
    using RN     = EncodingField< 5, 5 >;
    using RD     = EncodingField< 0, 5 >;

    bool         sf     {};
    std::uint8_t rm     {};
    std::uint8_t opcode {};
    std::uint8_t rn     {};
    std::uint8_t rd     {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits              |
            SF::encode(sf)         |
            RM::encode(rm)         |
            OPCODE::encode(opcode) |
            RN::encode(rn)         |
            RD::encode(rd);
    }
};

struct DataProcessingOneSourceLayout {
    static constexpr std::uint32_t FixedBits = 0x5AC00000u;

    bool         sf     {};
    std::uint8_t opcode {};
    std::uint8_t rn     {};
    std::uint8_t rd     {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return FixedBits                            |
               EncodingField<31, 1>::encode(sf)    |
               EncodingField<10, 6>::encode(opcode) |
               EncodingField< 5, 5>::encode(rn)     |
               EncodingField< 0, 5>::encode(rd);
    }
};

struct ConditionalSelectLayout {
    static constexpr std::uint32_t FixedBits = 0x1A800000u;

    bool         sf   {};
    std::uint8_t rm   {};
    std::uint8_t cond {};
    std::uint8_t rn   {};
    std::uint8_t rd   {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return FixedBits                           |
               EncodingField<31, 1>::encode(sf)   |
               EncodingField<16, 5>::encode(rm)   |
               EncodingField<12, 4>::encode(cond) |
               EncodingField< 5, 5>::encode(rn)   |
               EncodingField< 0, 5>::encode(rd);
    }
};

struct ConditionalSetLayout {
    static constexpr std::uint32_t FixedBits =
        0x1A9F07E0u;

    using SF   = EncodingField<31, 1 >;
    using COND = EncodingField<12, 4 >;
    using RD   = EncodingField< 0, 5 >;

    bool         sf   {};
    std::uint8_t cond {};
    std::uint8_t rd   {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits          |
            SF::encode(sf)     |
            COND::encode(cond) |
            RD::encode(rd);
    }
};

struct CmpCmnImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x3100001Fu;

    using SF    = EncodingField<31, 1 >;
    using OP    = EncodingField<30, 1 >;
    using SH    = EncodingField<22, 1 >;
    using IMM12 = EncodingField<10, 12>;
    using RN    = EncodingField< 5, 5 >;

    bool          sf    {};
    bool          op    {};
    bool          sh    {};
    std::uint16_t imm12 {};
    std::uint8_t  rn    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            SF::encode(sf)       |
            OP::encode(op)       |
            SH::encode(sh)       |
            IMM12::encode(imm12) |
            RN::encode(rn);
    }
};

struct CmpCmnShiftedRegisterLayout {
    static constexpr std::uint32_t FixedBits =
        0x2B00001Fu;

    using SF    = EncodingField<31, 1 >;
    using OP    = EncodingField<30, 1 >;
    using SHIFT = EncodingField<22, 2 >;
    using RM    = EncodingField<16, 5 >;
    using IMM6  = EncodingField<10, 6 >;
    using RN    = EncodingField< 5, 5 >;

    bool          sf    {};
    bool          op    {};
    std::uint8_t  shift {};
    std::uint8_t  rm    {};
    std::uint8_t  imm6  {};
    std::uint8_t  rn    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            SF::encode(sf)       |
            OP::encode(op)       |
            SHIFT::encode(shift) |
            RM::encode(rm)       |
            IMM6::encode(imm6)   |
            RN::encode(rn);
    }
};

struct CmpCmnExtendedRegisterLayout {
    static constexpr std::uint32_t FixedBits =
        0x2B20001Fu;

    using SF     = EncodingField<31, 1 >;
    using OP     = EncodingField<30, 1 >;
    using RM     = EncodingField<16, 5 >;
    using OPTION = EncodingField<13, 3 >;
    using IMM3   = EncodingField<10, 3 >;
    using RN     = EncodingField< 5, 5 >;

    bool          sf     {};
    bool          op     {};
    std::uint8_t  rm     {};
    std::uint8_t  option {};
    std::uint8_t  imm3   {};
    std::uint8_t  rn     {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits              |
            SF::encode(sf)         |
            OP::encode(op)         |
            RM::encode(rm)         |
            OPTION::encode(option) |
            IMM3::encode(imm3)     |
            RN::encode(rn);
    }
};

struct MemoryUnsignedImmediateOffsetLayout {
    static constexpr std::uint32_t FixedBits =
        0x39000000u;

    using SIZE   = EncodingField<30, 2 >;
    using OPC    = EncodingField<22, 2 >;
    using IMM12  = EncodingField<10, 12>;
    using RN     = EncodingField< 5, 5 >;
    using RT     = EncodingField< 0, 5 >;

    std::uint8_t  size   {};
    std::uint8_t  opc    {};
    std::uint16_t imm12  {};
    std::uint8_t  rn     {};
    std::uint8_t  rt     {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            SIZE::encode(size)   |
            OPC::encode(opc)     |
            IMM12::encode(imm12) |
            RN::encode(rn)       |
            RT::encode(rt);
    }
};

struct MemorySignedImmediateOffsetLayout {
    static constexpr std::uint32_t FixedBits =
        0x38000000u;

    using SIZE = EncodingField<30, 2 >;
    using OPC  = EncodingField<22, 2 >;
    using IMM9 = EncodingField<12, 9 >;
    using MODE = EncodingField<10, 2 >;
    using RN   = EncodingField< 5, 5 >;
    using RT   = EncodingField< 0, 5 >;

    std::uint8_t  size {};
    std::uint8_t  opc  {};
    std::uint16_t imm9 {};
    std::uint8_t  mode {};
    std::uint8_t  rn   {};
    std::uint8_t  rt   {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits          |
            SIZE::encode(size) |
            OPC::encode(opc)   |
            IMM9::encode(imm9) |
            MODE::encode(mode) |
            RN::encode(rn)     |
            RT::encode(rt);
    }
};

struct MemoryRegisterOffsetLayout {
    static constexpr std::uint32_t FixedBits =
        0x38200800u;

    using SIZE   = EncodingField<30, 2 >;
    using OPC    = EncodingField<22, 2 >;
    using RM     = EncodingField<16, 5 >;
    using OPTION = EncodingField<13, 3 >;
    using S      = EncodingField<12, 1 >;
    using RN     = EncodingField< 5, 5 >;
    using RT     = EncodingField< 0, 5 >;

    std::uint8_t  size   {};
    std::uint8_t  opc    {};
    std::uint8_t  rm     {};
    std::uint8_t  option {};
    std::uint8_t  s      {};
    std::uint8_t  rn     {};
    std::uint8_t  rt     {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits              |
            SIZE::encode(size)     |
            OPC::encode(opc)       |
            RM::encode(rm)         |
            OPTION::encode(option) |
            S::encode(s)           |
            RN::encode(rn)         |
            RT::encode(rt);
    }
};

struct LoadPCRelativeOffsetLayout {
    static constexpr std::uint32_t FixedBits =
        0x18000000u;

    using OPC   = EncodingField<30, 2 >;
    using IMM19 = EncodingField< 5, 19>;
    using RT    = EncodingField< 0, 5 >;

    std::uint8_t  opc   {};
    std::uint32_t imm19 {};
    std::uint8_t  rt    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            OPC::encode(opc)     |
            IMM19::encode(imm19) |
            RT::encode(rt);
    }
};

struct UnconditionalBranchImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x14000000u;

    using OP    = EncodingField<31, 1 >;
    using IMM26 = EncodingField< 0, 26>;

    std::uint8_t  op    {};
    std::uint32_t imm26 {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            OP::encode(op)       |
            IMM26::encode(imm26);
    }
};

struct UnconditionalBranchRegisterLayout {
    static constexpr std::uint32_t FixedBits =
        0xD61F0000u;

    using OPC = EncodingField<21, 4 >;
    using RN  = EncodingField< 5, 5 >;

    std::uint8_t opc {};
    std::uint8_t rn  {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits        |
            OPC::encode(opc) |
            RN::encode(rn);
    }
};

struct ConditionalBranchImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x54000000u;

    using IMM19 = EncodingField< 5, 19>;
    using COND  = EncodingField< 0, 4 >;

    std::uint32_t imm19 {};
    std::uint8_t  cond  {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            IMM19::encode(imm19) |
            COND::encode(cond);
    }
};

struct CompareAndBranchImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x34000000u;

    using SF    = EncodingField<31, 1 >;
    using OP    = EncodingField<24, 1 >;
    using IMM19 = EncodingField< 5, 19>;
    using RT    = EncodingField< 0, 5 >;

    bool          sf    {};
    bool          op    {};
    std::uint32_t imm19 {};
    std::uint8_t  rt    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            SF::encode(sf)       |
            OP::encode(op)       |
            IMM19::encode(imm19) |
            RT::encode(rt);
    }
};

struct TestBitAndBranchImmediateLayout {
    static constexpr std::uint32_t FixedBits =
        0x36000000u;

    using B5    = EncodingField<31, 1 >;
    using OP    = EncodingField<24, 1 >;
    using B40   = EncodingField<19, 5 >;
    using IMM14 = EncodingField< 5, 14>;
    using RT    = EncodingField< 0, 5 >;

    bool          b5    {};
    bool          op    {};
    std::uint8_t  b40   {};
    std::uint16_t imm14 {};
    std::uint8_t  rt    {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits            |
            B5::encode(b5)       |
            OP::encode(op)       |
            B40::encode(b40)     |
            IMM14::encode(imm14) |
            RT::encode(rt);
    }
};

struct NopLayout {
    static constexpr std::uint32_t FixedBits =
        0xD503201Fu;

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits;
    }
};

struct DmbLayout {
    static constexpr std::uint32_t FixedBits =
        0xD50330BFu;

    using CRM = EncodingField< 8, 4 >;

    std::uint8_t CRm {};

    [[nodiscard]]
    constexpr std::uint32_t encode() const noexcept {
        return
            FixedBits        |
            CRM::encode(CRm);
    }
};

}
}

#endif
