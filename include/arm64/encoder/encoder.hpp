#ifndef ARM64_ENCODER_HPP
#define ARM64_ENCODER_HPP

#include "../../encoder.hpp"
#include "../instruction.hpp"
#include "encoding_layouts.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64Encoder final : public Encoder {
public:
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
};

}
}

#endif