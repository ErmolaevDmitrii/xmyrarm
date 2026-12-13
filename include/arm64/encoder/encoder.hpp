#ifndef ARM64_ENCODER_HPP
#define ARM64_ENCODER_HPP

#include <array>

#include "../../encoder.hpp"
#include "../instruction.hpp"
#include "encoding_layouts.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64Encoder final : public Encoder {
public:
    using EncodindWord = std::uint32_t;
    [[nodiscard]]
    EncodeResult encode(const Instruction& instruction) const override;
private:
    [[nodiscard]]
    EncodeResult encodeArithmetics(
        const ARM64Instruction& instruction
    ) const noexcept;

    [[nodiscard]]
    EncodeResult encodeLogical(
        const ARM64Instruction& instruction
    ) const noexcept;

    [[nodiscard]]
    EncodeResult encodeMove(
        const ARM64Instruction& instruction
    ) const noexcept;

    [[nodiscard]]
    EncodeResult encodeShift(
        const ARM64Instruction& instruction
    ) const noexcept;

    [[nodiscard]]
    EncodeResult encodeConditional(
        const ARM64Instruction& instruction
    ) const noexcept;

    [[nodiscard]]
    EncodeResult encodeMemory(
        const ARM64Instruction& instruction
    ) const noexcept;

    [[nodiscard]]
    EncodeResult encodeBranch(
        const ARM64Instruction& instruction
    ) const noexcept;

    [[nodiscard]]
    EncodeResult encodeSystem(
        const ARM64Instruction& instruction
    ) const noexcept;

    [[nodiscard]]
    const std::vector<std::uint8_t>
    wordToBytes(EncodindWord word) const noexcept {
        return {
            static_cast<std::uint8_t>(word),
            static_cast<std::uint8_t>(word >> 8),
            static_cast<std::uint8_t>(word >> 16),
            static_cast<std::uint8_t>(word >> 24)
        };
    }

    [[nodiscard]]
    const std::uint32_t encodeRegister(
        const RegisterOperand& op
    ) const noexcept {
        return static_cast<std::uint32_t>(op.reg.id);
    }
};

}
}

#endif