#ifndef ARM64_INSTRUCTION_INSTRUCTION_OPCODE_HPP
#define ARM64_INSTRUCTION_INSTRUCTION_OPCODE_HPP

#include <cstdint>

namespace xmyrarm {
namespace arm64 {

enum class InstructionOpcode : std::uint8_t {
    // Arithmetic
    ADD,
    SUB,
    MUL,
    SMULL,
    UMULL,
    SDIV,
    UDIV,
    MSUB,

    // Logical
    AND,
    ORR,
    EOR,

    // Shift
    LSL,
    LSR,
    ASR,

    // Data movement
    MOV,
    MOVZ,
    MOVK,
    MOVN,

    // Comparison
    CMP,
    CMN,
    CSET,

    // Load
    LDR,
    LDRB,
    LDRH,
    LDRSB,
    LDRSH,

    // Store
    STR,
    STRB,
    STRH,

    // Control flow
    B,
    B_COND,
    BR,
    BL,
    BLR,
    RET,

    // Miscellaneous
    NOP,
    DMB,

    BIC,
    ORN,
    EON,
    CLZ,
    RBIT,
    REV,
    RORV,
    CSEL
};

}
}

#endif
