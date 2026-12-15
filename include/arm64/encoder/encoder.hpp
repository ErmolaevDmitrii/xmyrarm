#ifndef ARM64_ENCODER_HPP
#define ARM64_ENCODER_HPP

#include <array>
#include <optional>

#include "../../encoder.hpp"
#include "../instruction.hpp"
#include "encoding_layouts.hpp"
#include "encoder_immediates.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64Encoder final : public Encoder {
public:
    using EncodingWord = std::uint32_t;
    [[nodiscard]]
    EncodeResult encode(const Instruction& instruction) const override;
private:
    [[nodiscard]]
    EncodeResult encodeArithmetics(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeMultiplyDivide(const ARM64Instruction& instruction) const;

    [[nodiscard]]
    EncodeResult encodeLogical(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeMoveWide(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeMove(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeShift(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeCompare(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeConditionalSet(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeUnaryRegister(const ARM64Instruction& instruction) const;

    [[nodiscard]]
    EncodeResult encodeConditionalSelect(const ARM64Instruction& instruction) const;

    [[nodiscard]]
    EncodeResult encodeMemory(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeBranch(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    EncodeResult encodeSystem(
        const ARM64Instruction& instruction
    ) const;

    [[nodiscard]]
    static std::optional<std::uint8_t>
    getRegisterID(const RegisterOperand& reg) {
        if (reg.isVirtualRegister()) {
            return std::nullopt;
        }

        const auto& phys = std::get<PhysicalRegister>(reg.reg);
        return phys.id;
    }

    [[nodiscard]]
    static const std::vector<std::uint8_t>
    wordToBytes(EncodingWord word) {
        return {
            static_cast<std::uint8_t>(word),
            static_cast<std::uint8_t>(word >> 8),
            static_cast<std::uint8_t>(word >> 16),
            static_cast<std::uint8_t>(word >> 24)
        };
    }
};

}
}

#endif
