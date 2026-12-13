#ifndef DECODER_HPP
#define DECODER_HPP

#include <span>
#include <cstdint>
#include <expected>
#include <memory>

#include "instruction.hpp"

namespace xmyrarm {

enum class DecodeError {
    TranslatedInstruction,
    InvalidEncodedInstruction,
    UnsupportedInstruction
};

using DecodeResult = std::expected<
    std::unique_ptr<Instruction>,
    DecodeError
>;

class Decoder {
public:
    virtual ~Decoder() = default;

    [[nodiscard]]
    virtual DecodeResult decode(
        std::span<const std::uint8_t> bytes
    ) const = 0;
};

}

#endif