#include "riscv/decoder.hpp"

namespace xmyrarm{
namespace riscv {

DecodeResult
RV32IM_ZbbDecoder::decode(std::span<const std::uint8_t> bytes) const {
    BytesPackResult word_opt = packBytes(bytes);

    if (word_opt == std::nullopt)
        return std::unexpected(DecodeError::UnsupportedInstruction);

    std::uint32_t word = *word_opt;

    return decodeWord(word);
}

RV32IM_ZbbDecoder::BytesPackResult
RV32IM_ZbbDecoder::packBytes(const std::span<const std::uint8_t>& bytes) const noexcept {
    if (bytes.size() != 4)
        return std::nullopt;

    std::uint32_t packResult = 0;

    for (std::size_t i = 0; i < bytes.size(); ++i) {
        packResult |= static_cast<std::uint32_t>(bytes[i]) << (8 * i);
    }

    return packResult;
}

DecodeResult
RV32IM_ZbbDecoder::decodeWord(const std::uint32_t &word) const {
    OpcodeDecodeResult opcode_opt = decodeOpcode(word);

    if (opcode_opt == std::nullopt) {
        return std::unexpected(DecodeError::UnsupportedInstruction);
    }

    Opcode opcode = *opcode_opt;

    Format format = decodeFormat(opcode);

    InstructionOpcodeDecodeResult instructionOpcode_opt =
        decodeInstructionOpcode(word, opcode);

    if (instructionOpcode_opt == std::nullopt) {
        return std::unexpected(DecodeError::InvalidEncodedInstruction);
    }

    InstructionOpcode instructionOpcode = *instructionOpcode_opt;

    OperandsDecodeResult
    operands_opt = decodeOperands(
        word,
        format,
        instructionOpcode
    );

    if (operands_opt == std::nullopt) {
        return std::unexpected(DecodeError::InvalidEncodedInstruction);
    }

    Operands operands = *operands_opt;

    using GuestInstruction = RV32IM_ZbbInstruction;
    return std::make_unique<GuestInstruction>(instructionOpcode, operands);
}

RV32IM_ZbbDecoder::OpcodeDecodeResult
RV32IM_ZbbDecoder::decodeOpcode(const std::uint32_t &word) const noexcept {
    std::uint8_t wordOpcodePart = word & 0x7f;

    switch (wordOpcodePart) {
        case std::to_underlying(Opcode::LOAD):
        case std::to_underlying(Opcode::MISC_MEM):
        case std::to_underlying(Opcode::OP_IMM):
        case std::to_underlying(Opcode::AUIPC):
        case std::to_underlying(Opcode::STORE):
        case std::to_underlying(Opcode::OP):
        case std::to_underlying(Opcode::LUI):
        case std::to_underlying(Opcode::BRANCH):
        case std::to_underlying(Opcode::JALR):
        case std::to_underlying(Opcode::JAL):
        case std::to_underlying(Opcode::SYSTEM):
            return static_cast<Opcode>(wordOpcodePart);
        default:
            return std::nullopt;
    }
}

Format
RV32IM_ZbbDecoder::decodeFormat(const Opcode& opcode) const noexcept {
    switch (opcode) {
        case Opcode::OP:
            return Format::R;
        case Opcode::LOAD:
        case Opcode::MISC_MEM:
        case Opcode::OP_IMM:
        case Opcode::JALR:
        case Opcode::SYSTEM:
            return Format::I;
        case Opcode::STORE:
            return Format::S;
        case Opcode::BRANCH:
            return Format::B;
        case Opcode::LUI:
        case Opcode::AUIPC:
            return Format::U;
        case Opcode::JAL:
            return Format::J;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeInstructionOpcode(
    const std::uint32_t& word,
    const Opcode&   opcode
) const noexcept {
    switch (opcode)
    {
        case Opcode::LOAD:
            return decodeLoadOpcodeInstruction(word);
        case Opcode::MISC_MEM:
            return decodeMiscMemOpcodeInstruction(word);
        case Opcode::OP_IMM:
            return decodeOpImmOpcodeInstruction(word);
        case Opcode::AUIPC:
            return decodeAuiPcOpcodeInstruction();
        case Opcode::STORE:
            return decodeStoreOpcodeInstruction(word);
        case Opcode::OP:
            return decodeOpOpcodeInstruction(word);
        case Opcode::LUI:
            return decodeLuiOpcodeInstruction();
        case Opcode::BRANCH:
            return decodeBranchOpcodeInstruction(word);
        case Opcode::JALR:
            return decodeJalrOpcodeInstruction(word);
        case Opcode::JAL:
            return decodeJalOpcodeInstruction();
        case Opcode::SYSTEM:
            return decodeSystemOpcodeInstruction(word);
        default:
            return std::nullopt;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeLoadOpcodeInstruction (const std::uint32_t& word) const noexcept {
    const std::uint8_t funct3 = decodeFunct3(word);

    switch(funct3) {
        case 0x0:
            return InstructionOpcode::LB;
        case 0x1:
            return InstructionOpcode::LH;
        case 0x2:
            return InstructionOpcode::LW;
        case 0x4:
            return InstructionOpcode::LBU;
        case 0x5:
            return InstructionOpcode::LHU;
        default:
            return std::nullopt;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeMiscMemOpcodeInstruction (const std::uint32_t& word) const noexcept {
    const std::uint8_t funct3 = decodeFunct3(word);

    switch(funct3) {
        case 0x0:
            return InstructionOpcode::FENCE;
        default:
            return std::nullopt;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeOpImmOpcodeInstruction (const std::uint32_t& word) const noexcept {
    const std::uint8_t funct3 = decodeFunct3(word);
    const std::uint8_t funct7 = decodeFunct7(word);

    switch(funct3) {
        case 0x0:
            return InstructionOpcode::ADDI;
        case 0x1:
            if (funct7 == 0)
                return InstructionOpcode::SLLI;
            switch (word >> 20) {
                case 0x600: return InstructionOpcode::CLZ;
                case 0x601: return InstructionOpcode::CTZ;
                case 0x602: return InstructionOpcode::CPOP;
                case 0x604: return InstructionOpcode::SEXT_B;
                case 0x605: return InstructionOpcode::SEXT_H;
            }
            return std::nullopt;
        case 0x2:
            return InstructionOpcode::SLTI;
        case 0x3:
            return InstructionOpcode::SLTIU;
        case 0x4:
            return InstructionOpcode::XORI;
        case 0x5:
            if (funct7 == 0x00)
                return InstructionOpcode::SRLI;
            else if (funct7 == 0x20)
                return InstructionOpcode::SRAI;
            else if (funct7 == 0x30)
                return InstructionOpcode::RORI;
            else if ((word >> 20) == 0x287)
                return InstructionOpcode::ORC_B;
            else if ((word >> 20) == 0x698)
                return InstructionOpcode::REV8;
            return std::nullopt;
        case 0x6:
            return InstructionOpcode::ORI;
        case 0x7:
            return InstructionOpcode::ANDI;
        default:
            return std::nullopt;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeAuiPcOpcodeInstruction (void) const noexcept {
    return InstructionOpcode::AUIPC;
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeStoreOpcodeInstruction (const std::uint32_t& word) const noexcept {
    const std::uint8_t funct3 = decodeFunct3(word);

    switch (funct3) {
        case 0x0:
            return InstructionOpcode::SB;
        case 0x1:
            return InstructionOpcode::SH;
        case 0x2:
            return InstructionOpcode::SW;
        default:
        return std::nullopt;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeOpOpcodeInstruction (const std::uint32_t& word) const noexcept {
    const std::uint8_t funct3 = decodeFunct3(word);
    const std::uint8_t funct7 = decodeFunct7(word);

    if (funct7 == 0x01) {
        switch (funct3) {
            case 0b000: return InstructionOpcode::MUL;
            case 0b001: return InstructionOpcode::MULH;
            case 0b010: return InstructionOpcode::MULHSU;
            case 0b011: return InstructionOpcode::MULHU;
            case 0b100: return InstructionOpcode::DIV;
            case 0b101: return InstructionOpcode::DIVU;
            case 0b110: return InstructionOpcode::REM;
            case 0b111: return InstructionOpcode::REMU;

            default: return std::nullopt;
        }
    }

    if (funct7 == 0x05) {
        switch (funct3) {
            case 0x4: return InstructionOpcode::MIN;
            case 0x5: return InstructionOpcode::MINU;
            case 0x6: return InstructionOpcode::MAX;
            case 0x7: return InstructionOpcode::MAXU;
            default: return std::nullopt;
        }
    }
    if (funct7 == 0x30) {
        switch (funct3) {
            case 0x1: return InstructionOpcode::ROL;
            case 0x5: return InstructionOpcode::ROR;
            default: return std::nullopt;
        }
    }
    if (funct7 == 0x04 && funct3 == 0x4 && decodeRs2(word) == 0) {
        return InstructionOpcode::ZEXT_H;
    }

    switch (funct3) {
        case 0x0:
            if (funct7 == 0x00)
                return InstructionOpcode::ADD;
            else if (funct7 == 0x20)
                return InstructionOpcode::SUB;
            return std::nullopt;
        case 0x1:
            if (funct7 == 0x00)
                return InstructionOpcode::SLL;
            return std::nullopt;
        case 0x2:
            if (funct7 == 0x00)
                return InstructionOpcode::SLT;
            return std::nullopt;
        case 0x3:
            if (funct7 == 0x00)
                return InstructionOpcode::SLTU;
            return std::nullopt;
        case 0x4:
            if (funct7 == 0x00)
                return InstructionOpcode::XOR;
            else if (funct7 == 0x20)
                return InstructionOpcode::XNOR;
            return std::nullopt;
        case 0x5:
            if (funct7 == 0x00)
                return InstructionOpcode::SRL;
            else if (funct7 == 0x20)
                return InstructionOpcode::SRA;
            return std::nullopt;
        case 0x6:
            if (funct7 == 0x00)
                return InstructionOpcode::OR;
            else if (funct7 == 0x20)
                return InstructionOpcode::ORN;
            return std::nullopt;
        case 0x7:
            if (funct7 == 0x00)
                return InstructionOpcode::AND;
            else if (funct7 == 0x20)
                return InstructionOpcode::ANDN;
            return std::nullopt;
        default:
            return std::nullopt;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeLuiOpcodeInstruction (void) const noexcept {
    return InstructionOpcode::LUI;
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeBranchOpcodeInstruction (const std::uint32_t& word) const noexcept {
    const std::uint8_t funct3 = decodeFunct3(word);

    switch (funct3) {
        case 0x0:
            return InstructionOpcode::BEQ;
        case 0x1:
            return InstructionOpcode::BNE;
        case 0x4:
            return InstructionOpcode::BLT;
        case 0x5:
            return InstructionOpcode::BGE;
        case 0x6:
            return InstructionOpcode::BLTU;
        case 0x7:
            return InstructionOpcode::BGEU;
        default:
            return std::nullopt;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeJalrOpcodeInstruction (const std::uint32_t& word) const noexcept {
    const std::uint8_t funct3 = decodeFunct3(word);

    switch (funct3) {
        case 0x0:
            return InstructionOpcode::JALR;
        default:
            return std::nullopt;
    }
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeJalOpcodeInstruction (void) const noexcept {
    return InstructionOpcode::JAL;
}

RV32IM_ZbbDecoder::InstructionOpcodeDecodeResult
RV32IM_ZbbDecoder::decodeSystemOpcodeInstruction (const std::uint32_t& word) const noexcept {
    const std::uint8_t funct3 = decodeFunct3(word);

    switch (funct3) {
        case 0x0: {
            switch (word) {
                case 0x00000073:
                    return InstructionOpcode::ECALL;
                case 0x00100073:
                    return InstructionOpcode::EBREAK;
                default:
                    return std::nullopt;
            }
        }
        case 0x1:
            return InstructionOpcode::CSRRW;
        case 0x2:
            return InstructionOpcode::CSRRS;
        case 0x3:
            return InstructionOpcode::CSRRC;
        case 0x5:
            return InstructionOpcode::CSRRWI;
        case 0x6:
            return InstructionOpcode::CSRRSI;
        case 0x7:
            return InstructionOpcode::CSRRCI;
        default:
            return std::nullopt;
    }
    std::unreachable();
}


std::uint8_t
RV32IM_ZbbDecoder::decodeFunct3(const std::uint32_t& word) const noexcept {
    return (word & 0x00007000) >> 12;
}

std::uint8_t
RV32IM_ZbbDecoder::decodeFunct7(const std::uint32_t& word) const noexcept {
    return (word & 0xFE000000) >> 25;
}

RV32IM_ZbbDecoder::OperandsDecodeResult
RV32IM_ZbbDecoder::decodeOperands(
    const std::uint32_t&     word,
    const Format&            format,
    const InstructionOpcode& instructionOpcode
) const noexcept {
    switch (instructionOpcode) {
        case InstructionOpcode::ADD:
        case InstructionOpcode::SUB:
        case InstructionOpcode::SLL:
        case InstructionOpcode::SLT:
        case InstructionOpcode::SLTU:
        case InstructionOpcode::XOR:
        case InstructionOpcode::SRL:
        case InstructionOpcode::SRA:
        case InstructionOpcode::OR:
        case InstructionOpcode::AND:
        case InstructionOpcode::MUL:
        case InstructionOpcode::MULH:
        case InstructionOpcode::MULHSU:
        case InstructionOpcode::MULHU:
        case InstructionOpcode::DIV:
        case InstructionOpcode::DIVU:
        case InstructionOpcode::REM:
        case InstructionOpcode::REMU:
        case InstructionOpcode::ANDN:
        case InstructionOpcode::ORN:
        case InstructionOpcode::XNOR:
        case InstructionOpcode::MIN:
        case InstructionOpcode::MINU:
        case InstructionOpcode::MAX:
        case InstructionOpcode::MAXU:
        case InstructionOpcode::ROL:
        case InstructionOpcode::ROR:
            return Operands{
                .rd  = decodeRd (word),
                .rs1 = decodeRs1(word),
                .rs2 = decodeRs2(word)
            };
        case InstructionOpcode::ADDI:
        case InstructionOpcode::SLTI:
        case InstructionOpcode::SLTIU:
        case InstructionOpcode::XORI:
        case InstructionOpcode::ORI:
        case InstructionOpcode::ANDI:
        case InstructionOpcode::LB:
        case InstructionOpcode::LH:
        case InstructionOpcode::LW:
        case InstructionOpcode::LBU:
        case InstructionOpcode::LHU:
        case InstructionOpcode::JALR:
            return Operands{
                .rd  = decodeRd(word),
                .rs1 = decodeRs1(word),
                .imm = decodeImm(
                    word, format, instructionOpcode
                )
            };
        case InstructionOpcode::SLLI:
        case InstructionOpcode::SRLI:
        case InstructionOpcode::SRAI:
        case InstructionOpcode::RORI:
            return Operands{
                .rd    = decodeRd(word),
                .rs1   = decodeRs1(word),
                .shamt = decodeShamt(word)
            };
        case InstructionOpcode::CLZ:
        case InstructionOpcode::CTZ:
        case InstructionOpcode::CPOP:
        case InstructionOpcode::SEXT_B:
        case InstructionOpcode::SEXT_H:
        case InstructionOpcode::ZEXT_H:
        case InstructionOpcode::ORC_B:
        case InstructionOpcode::REV8:
            return Operands{
                .rd  = decodeRd(word),
                .rs1 = decodeRs1(word)
            };
        case InstructionOpcode::SB:
        case InstructionOpcode::SH:
        case InstructionOpcode::SW:
            return Operands{
                .rs1 = decodeRs1(word),
                .rs2 = decodeRs2(word),
                .imm = decodeImm(word, format, instructionOpcode)
            };
        case InstructionOpcode::BEQ :
        case InstructionOpcode::BNE :
        case InstructionOpcode::BLT:
        case InstructionOpcode::BGE :
        case InstructionOpcode::BLTU:
        case InstructionOpcode::BGEU:
            return Operands{
                .rs1 = decodeRs1(word),
                .rs2 = decodeRs2(word),
                .imm = decodeImm(word, format, instructionOpcode)
            };
        case InstructionOpcode::LUI:
        case InstructionOpcode::AUIPC:
        case InstructionOpcode::JAL:
            return Operands{
                .rd = decodeRd(word),
                .imm = decodeImm(word, format, instructionOpcode)
            };
        case InstructionOpcode::FENCE:
            return Operands{
                .fm = decodeFm(word),
                .pred = decodePred(word),
                .succ = decodeSucc(word)
            };
        case InstructionOpcode::ECALL:
        case InstructionOpcode::EBREAK:
            return Operands{};
        case InstructionOpcode::CSRRW:
        case InstructionOpcode::CSRRS:
        case InstructionOpcode::CSRRC:
            return Operands{
                .rd  = decodeRd(word),
                .rs1 = decodeRs1(word),
                .csr = decodeCsr(word)
            };
        case InstructionOpcode::CSRRWI:
        case InstructionOpcode::CSRRSI:
        case InstructionOpcode::CSRRCI:
            return Operands{
                .rd  = decodeRd(word),
                .imm = decodeImm(word, format, instructionOpcode),
                .csr = decodeCsr(word)
            };
        default:
            return std::nullopt;
    }
}

std::uint8_t
RV32IM_ZbbDecoder::decodeRd(const std::uint32_t& word) const noexcept {
    return ((word & 0x00000F80) >> 7);
}

std::uint8_t
RV32IM_ZbbDecoder::decodeRs1(const std::uint32_t& word) const noexcept {
    return ((word & 0x000F8000) >> 15);
}

std::uint8_t
RV32IM_ZbbDecoder::decodeRs2(const std::uint32_t& word) const noexcept {
    return ((word & 0x01F00000) >> 20);
}

Immediate
RV32IM_ZbbDecoder::decodeImm(
    const std::uint32_t&     word,
    const Format&            format,
    const InstructionOpcode& instructionOpcode
) const noexcept {
    Immediate imm;

    switch(format) {
        case Format::I:
            switch (instructionOpcode) {
                case InstructionOpcode::SLLI:
                case InstructionOpcode::SRLI:
                case InstructionOpcode::SRAI:
                    imm.u32 = (word & 0x1F000000) >> 20;
                    break;
                case InstructionOpcode::CSRRWI:
                case InstructionOpcode::CSRRSI:
                case InstructionOpcode::CSRRCI:
                    imm.u32 = (word & 0x000F8000) >> 15;
                    break;
                default:
                    imm.i32 = static_cast<int32_t>(word & 0xFFF00000) >> 20;
            }
            break;
        case Format::S:
            imm.i32 = static_cast<int32_t>(word & 0xFE000000) >> 20 |
                      static_cast<int32_t>(word & 0x00000F80) >> 7;
            break;
        case Format::B:
            imm.i32 = static_cast<int32_t>(word & 0x80000000) >> 19 |
                      static_cast<int32_t>(word & 0x00000080) << 4  |
                      static_cast<int32_t>(word & 0x7E000000) >> 20 |
                      static_cast<int32_t>(word & 0x00000F00) >> 7;
            break;
        case Format::U:
            imm.u32 = (word & 0xFFFFF000);
            break;
        case Format::J:
            imm.i32 = static_cast<int32_t>(word & 0x80000000) >> 11 |
                      static_cast<int32_t>(word & 0x000FF000)       |
                      static_cast<int32_t>(word & 0x00100000) >> 9  |
                      static_cast<int32_t>(word & 0x7FE00000) >> 20;
            break;
        default:
            imm.i32 = 0;
            break;
    }

    return imm;
}

std::uint8_t
RV32IM_ZbbDecoder::decodeShamt (const std::uint32_t& word) const noexcept {
    return (word & 0x01F00000) >> 20;
}

std::uint8_t
RV32IM_ZbbDecoder::decodeFm (const std::uint32_t& word) const noexcept {
    return (word & 0xF0000000) >> 28;
}

std::uint8_t
RV32IM_ZbbDecoder::decodePred (const std::uint32_t& word) const noexcept {
    return (word & 0x0F000000) >> 24;
}

std::uint8_t
RV32IM_ZbbDecoder::decodeSucc (const std::uint32_t& word) const noexcept {
    return (word & 0x00F00000) >> 20;
}

std::uint16_t
RV32IM_ZbbDecoder::decodeCsr (const std::uint32_t& word) const noexcept {
    return (word & 0xFFF00000) >> 20;
}


}
}
