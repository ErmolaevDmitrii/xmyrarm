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

class RV32IDecoder final : public Decoder {
public:
    DecodeResult decode(
        std::span<const uint8_t> bytes
    ) const override;

private:
    DecodeResult decodeWord (const uint32_t& word) const;
    
    using OpcodeDecodeResult = std::optional<Opcode>;
    OpcodeDecodeResult decodeOpcode (const uint32_t& word) const noexcept;
    
    Format decodeFormat (const Opcode& opcode) const noexcept;

    using InstructionOpcodeDecodeResult = std::optional<InstructionOpcode>;
    InstructionOpcodeDecodeResult decodeInstructionOpcode (
        const uint32_t& word,
        const Opcode&   opcode
    ) const noexcept;

    InstructionOpcodeDecodeResult decodeLoadOpcodeInstruction    (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeMiscMemOpcodeInstruction (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeOpImmOpcodeInstruction   (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeAuiPcOpcodeInstruction   (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeStoreOpcodeInstruction   (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeOpOpcodeInstruction      (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeLuiOpcodeInstruction     (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeBranchOpcodeInstruction  (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeJalrOpcodeInstruction    (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeJalOpcodeInstruction     (const std::uint32_t& word) const noexcept;
    InstructionOpcodeDecodeResult decodeSystemOpcodeInstruction  (const std::uint32_t& word) const noexcept;

    uint8_t decodeFunct3 (const std::uint32_t& word) const noexcept;
    uint8_t decodeFunct7 (const std::uint32_t& word) const noexcept;

    using OperandsDecodeResult = std::optional<Operands>;
    OperandsDecodeResult decodeOperands (
        const uint32_t&          word, 
        const Format&            format, 
        const InstructionOpcode& instructionOpcode
    ) const noexcept;

    uint8_t   decodeRd    (const uint32_t& word) const noexcept;
    uint8_t   decodeRs1   (const uint32_t& word) const noexcept;
    uint8_t   decodeRs2   (const uint32_t& word) const noexcept;
    uint8_t   decodeShamt (const uint32_t& word) const noexcept;
    uint8_t   decodeFm    (const uint32_t& word) const noexcept;
    uint8_t   decodePred  (const uint32_t& word) const noexcept;
    uint8_t   decodeSucc  (const uint32_t& word) const noexcept;
    Immediate decodeImm   (
        const uint32_t&          word, 
        const Format&            format, 
        const InstructionOpcode& instructionOpcode
    ) const noexcept;
};

}
}

#endif