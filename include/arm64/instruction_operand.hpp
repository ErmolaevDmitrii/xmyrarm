#ifndef ARM64_INSTRUCTION_OPERAND_HPP
#define ARM64_INSTRUCTION_OPERAND_HPP

#include <cstdint>
#include <cstddef>
#include <variant>

namespace xmyrarm {
namespace arm64 {

enum class RegisterType : std::uint8_t {
    GPR, // General-purpose numeric indexed registers
    SP,  // Stack pointer
    ZR   // Zero register
};

struct Register {
    std::uint8_t id;
    RegisterType type;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

enum class RegisterWidth : std::uint8_t {
    W = 32, // 32 bits
    X = 64 // 64 bits
};

struct RegisterOperand {
    Register      reg;
    RegisterWidth width;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

enum class ShiftedRegisterType : std::uint8_t {
    LSL = 0b00, // logical shift left
    LSR = 0b01, // logical shift right
    ASR = 0b10, // arithmetic shift right
    ROR = 0b11  // rotate right
};

struct ShiftedRegisterOperand {
    RegisterOperand     reg;
    ShiftedRegisterType shiftType;
    std::uint8_t        shamt; // shift amount

    [[nodiscard]]
    bool isValid() const noexcept;
};

enum class ExtendedRegisterType : std::uint8_t {
    UXTB = 0b000, //  8 bit source zero extension
    UXTH = 0b001, // 16 bit source zero extension
    UXTW = 0b010, // 32 bit source zero extension
    UXTX = 0b011, // 64 bit source zero extension
    SXTB = 0b100, //  8 bit source sign extension
    SXTH = 0b101, // 16 bit source sign extension
    SXTW = 0b110, // 32 bit source sign extension
    SXTX = 0b111  // 64 bit source sign extension
};

struct ExtendedRegisterOperand {
    RegisterOperand      reg;
    ExtendedRegisterType extendType;
    std::uint8_t         shamt;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

enum class AddressingMode : std::uint8_t {
    Offset,
    PreIndexed,
    PostIndexed
};

struct ImmediateMemoryOffsetOperand {
    std::int64_t  value;
    AddressingMode mode;

    [[nodiscard]]
    bool isValid() const noexcept;
};

using MemoryOffsetOperand = std::variant<
    ImmediateMemoryOffsetOperand,
    ExtendedRegisterOperand,
    ShiftedRegisterOperand
>;

struct MemoryOperand {
    Register            base;
    MemoryOffsetOperand offset;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

struct ImmediateOperand {
    std::uint64_t value;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

using Operand = std::variant<
    RegisterOperand,
    ImmediateOperand,
    ShiftedRegisterOperand,
    ExtendedRegisterOperand,
    MemoryOperand
>;

[[nodiscard]]
bool isValidOperand(const Operand& operand) noexcept;

}
}

#endif