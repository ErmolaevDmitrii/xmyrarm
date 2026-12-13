#ifndef ENCODER_HPP
#define ENCODER_HPP

#include <cstdint>
#include <expected>
#include <vector>
#include <memory>

#include "instruction.hpp"

namespace xmyrarm {

enum class EncodeError : std::uint8_t {
    UnsupportedInstruction,
    UnsupportedOpcode,
    InvalidInstruction,
    InvalidOperandLayout,
    InvalidOperands,
    InvalidImmediate,
    InstructionNotImplemented
};

using EncodedInstruction = std::vector<std::uint8_t>;

using EncodeResult = std::expected<
    EncodedInstruction,
    EncodeError
>;

class Encoder {
public:
    virtual ~Encoder() = default;

    [[nodiscard]]
    virtual EncodeResult encode(
        const Instruction& instruction
    ) const = 0;
};

}

#endif