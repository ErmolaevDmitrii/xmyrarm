#ifndef RISCV_INSTRUCTION_HPP
#define RISCV_INSTRUCTION_HPP

#include <cstdint>
#include <optional>

#include "../instruction.hpp"

namespace xmyrarm {
namespace riscv {

enum class Opcode : std::uint8_t {
    LOAD     = 0x03,
    LOADFP   = 0x07,
    MISC_MEM = 0x0F,
    OP_IMM   = 0x13,
    AUIPC    = 0x17,
    STORE    = 0x23,
    STOREFP  = 0x27,
    OP       = 0x33,
    LUI      = 0x37,
    MADD     = 0x43,
    MSUB     = 0x47,
    NMSUB    = 0x4B,
    NMADD    = 0x4F,
    OPFP     = 0x53,
    BRANCH   = 0x63,
    JALR     = 0x67,
    JAL      = 0x6F,
    SYSTEM   = 0x73
};

enum class Format : std::uint8_t {
    R,   // funct7, rs2, rs1, funct3, rd
    I,   // imm[11:0], rs1, funct3, rd
    S,   // imm[11:5], rs2, rs1, funct3, [4:0] immediate
    B,   // imm[12|10:5], rs2, rs1, funct3, imm[4:1|11]
    U,   // imm[31:12], rd
    J,   // imm[20|10:1|11|19:12], rd
    R4   // rs3, fmt, rs2, rs1, rm, rd
};

union Immediate {
    std::uint32_t u32;
    std::int32_t  i32;
};

struct Operands {
    std::optional<std::uint8_t>   rd;
    std::optional<std::uint8_t>   rs1;
    std::optional<std::uint8_t>   rs2;
    std::optional<Immediate>      imm;
    std::optional<std::uint8_t>   shamt;
    std::optional<std::uint8_t>   fm;
    std::optional<std::uint8_t>   pred;
    std::optional<std::uint8_t>   succ;
    std::optional<std::uint16_t>  csr;
    std::optional<std::uint8_t>   fd;
    std::optional<std::uint8_t>   fs1;
    std::optional<std::uint8_t>   fs2;
    std::optional<std::uint8_t>   fs3;
    std::optional<std::uint8_t>   rm;
};

enum class InstructionOpcode : std::uint8_t {
    // Register-register arithmetic (R-type)
    ADD,
    SUB,
    SLL,
    SLT,
    SLTU,
    XOR,
    SRL,
    SRA,
    OR,
    AND,

    // Register-immediate arithmetic (I-type)
    ADDI,
    SLLI,
    SLTI,
    SLTIU,
    XORI,
    SRLI,
    SRAI,
    ORI,
    ANDI,

    // Memory loads (I-type)
    LB,
    LH,
    LW,
    LBU,
    LHU,

    // Memory stores (S-type)
    SB,
    SH,
    SW,

    // Conditional branches (B-type)
    BEQ,
    BNE,
    BLT,
    BGE,
    BLTU,
    BGEU,

    // Upper immediate operations (U-type)
    LUI,
    AUIPC,

    // Unconditional jumps
    JAL,     // J-type
    JALR,    // I-type

    // Memory ordering (I-type)
    FENCE,

    // System instructions (I-type)
    ECALL,
    EBREAK,

    // Integer multiplication and division (M extension)
    MUL,
    MULH,
    MULHSU,
    MULHU,
    DIV,
    DIVU,
    REM,
    REMU,

    // Basic bit manipulation (Zbb extension)
    ANDN,
    ORN,
    XNOR,
    CLZ,
    CTZ,
    CPOP,
    MIN,
    MINU,
    MAX,
    MAXU,
    SEXT_B,
    SEXT_H,
    ZEXT_H,
    ROL,
    ROR,
    RORI,
    ORC_B,
    REV8,

    // Control Status registers acesss instructions (Zicsr extension)
    CSRRW,
    CSRRS,
    CSRRC,
    CSRRWI,
    CSRRSI,
    CSRRCI,

    // Floating point instructions (F extension)
    FLW,
    FSW,
    FMADD_S,
    FMSUB_S,
    FNMSUB_S,
    FNMADD_S,
    FADD_S,
    FSUB_S,
    FMUL_S,
    FDIV_S,
    FSQRT_S,
    FSGNJ_S,
    FSGNJN_S,
    FSGNJX_S,
    FMIN_S,
    FMAX_S,
    FEQ_S,
    FLT_S,
    FLE_S,
    FCVT_W_S,
    FCVT_WU_S,
    FCVT_S_W,
    FCVT_S_WU,
    FMV_X_W,
    FMV_W_X,
    FCLASS_S
};

class RV32IM_ZbbInstruction final : public Instruction {
public:
    InstructionOpcode opcode;
    Operands operands;

    explicit RV32IM_ZbbInstruction(
        InstructionOpcode opcode,
        Operands operands
    ) : opcode(opcode), operands(operands) {}

    Architecture architecture() const noexcept override {
        return Architecture::rv32im_zbb;
    }

    std::size_t size() const noexcept override {
        return 4;
    }
};

}
}

#endif
