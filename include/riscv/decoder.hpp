#ifndef RISCV_DECODER_HPP
#define RISCV_DECODER_HPP

#include <span>
#include <optional>
#include <memory>
#include <cstdint>
#include <utility>

#include "../decoder.hpp"
#include "instruction.hpp"

namespace xmyrarm {
namespace riscv {

class RV32IM_ZbbDecoder final : public Decoder {
public:
    DecodeResult decode(
        std::span<const std::uint8_t> bytes
    ) const override;

private:
    DecodeResult decodeWord (const std::uint32_t& word) const;

    using BytesPackResult = std::optional<std::uint32_t>;
    BytesPackResult packBytes(const std::span<const std::uint8_t>& bytes) const noexcept;

    using OpcodeDecodeResult = std::optional<Opcode>;
    OpcodeDecodeResult decodeOpcode (const std::uint32_t& word) const noexcept;

    Format decodeFormat (const Opcode& opcode) const noexcept;

    using InstructionOpcodeDecodeResult = std::optional<InstructionOpcode>;
    InstructionOpcodeDecodeResult decodeInstructionOpcode (
        const std::uint32_t& word,
        const Opcode&        opcode
    ) const noexcept;

    InstructionOpcodeDecodeResult decodeLoadOpcodeInstruction    (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeMiscMemOpcodeInstruction (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeOpImmOpcodeInstruction   (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeAuiPcOpcodeInstruction   (void                     ) const noexcept;
    InstructionOpcodeDecodeResult decodeStoreOpcodeInstruction   (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeOpOpcodeInstruction      (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeLuiOpcodeInstruction     (void                     ) const noexcept;
    InstructionOpcodeDecodeResult decodeBranchOpcodeInstruction  (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeJalrOpcodeInstruction    (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeJalOpcodeInstruction     (void                     ) const noexcept;
    InstructionOpcodeDecodeResult decodeSystemOpcodeInstruction  (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeFusedFpOpcodeInstruction(const std::uint32_t& word, Opcode opcode) const noexcept;
    InstructionOpcodeDecodeResult decodeOpFpOpcodeInstruction   (const std::uint32_t& word) const noexcept;

    std::uint8_t decodeFunct3 (const std::uint32_t& word) const noexcept;
    std::uint8_t decodeFunct7 (const std::uint32_t& word) const noexcept;

    using OperandsDecodeResult = std::optional<Operands>;
    OperandsDecodeResult decodeOperands (
        const std::uint32_t&     word,
        const Format&            format,
        const InstructionOpcode& instructionOpcode
    ) const noexcept;

    std::uint8_t   decodeRd    (const std::uint32_t& word) const noexcept;
    std::uint8_t   decodeRs1   (const std::uint32_t& word) const noexcept;
    std::uint8_t   decodeRs2   (const std::uint32_t& word) const noexcept;
    std::uint8_t   decodeRs3   (const std::uint32_t& word) const noexcept;
    std::uint8_t   decodeShamt (const std::uint32_t& word) const noexcept;
    std::uint8_t   decodeFm    (const std::uint32_t& word) const noexcept;
    std::uint8_t   decodePred  (const std::uint32_t& word) const noexcept;
    std::uint8_t   decodeSucc  (const std::uint32_t& word) const noexcept;
    std::uint16_t  decodeCsr   (const std::uint32_t& word) const noexcept;
    Immediate decodeImm   (
        const std::uint32_t&     word,
        const Format&            format,
        const InstructionOpcode& instructionOpcode
    ) const noexcept;
};

}
}

#endif
