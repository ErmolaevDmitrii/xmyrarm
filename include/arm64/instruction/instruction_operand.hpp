#ifndef ARM64_INSTRUCTION_INSTRUCTION_OPERAND_HPP
#define ARM64_INSTRUCTION_INSTRUCTION_OPERAND_HPP

#include <cstdint>
#include <cstddef>
#include <variant>
#include <limits>

#include "../../cpu_state.hpp"

namespace xmyrarm {
namespace arm64 {

enum class RegisterType : std::uint8_t {
    GPR, // General-purpose numeric indexed registers
    SP,  // Stack pointer
    ZR   // Zero register
};

struct VirtualRegister {
    std::uint32_t id;
};

struct PhysicalRegister {
    std::uint8_t id;
    RegisterType type;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

using Register = std::variant<
    VirtualRegister,
    PhysicalRegister
>;

enum class RegisterWidth : std::uint8_t {
    W = 32, // 32 bits
    X = 64 // 64 bits
};

struct RegisterOperand {
    Register      reg;
    RegisterWidth width;

    [[nodiscard]]
    bool isValid(void) const noexcept;

    [[nodiscard]]
    inline bool isPhysicalRegister(void) const noexcept {
        return std::holds_alternative<PhysicalRegister>(reg);
    }

    [[nodiscard]]
    inline bool isVirtualRegister(void) const noexcept {
        return std::holds_alternative<VirtualRegister>(reg);
    }

    [[nodiscard]]
    inline RegisterType getRegisterType(void) const noexcept {
        if (const auto* phys = std::get_if<PhysicalRegister>(&reg)) {
            return phys->type;
        }

        return RegisterType::GPR;
    }

    std::uint32_t getRegisterID(void) const noexcept {
        if (const auto* phys = std::get_if<PhysicalRegister>(&reg)) {
            return static_cast<uint32_t>(phys->id);
        }

        const auto& virt = std::get<VirtualRegister>(reg);
        return virt.id;
    }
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
    RegisterOperand     base;
    MemoryOffsetOperand offset;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

struct GuestMemoryOperand {
    RegisterOperand address;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

struct GuestRegisterOperand {
    GuestRegisterId id;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

struct ImmediateOperand {
    std::uint64_t value;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

struct GuestBranchTargetOperand {
    struct ImmediateTarget {
        // Absolute guest address in the indicated width.
        std::uint64_t address;
        RegisterWidth width;
    };

    std::variant<ImmediateTarget, RegisterOperand> target;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

struct GuestSyscallOperand {
    // A guest syscall exit pending control-flow lowering.
    std::uint64_t instructionPC;
    std::uint64_t resumePC;
    RegisterWidth width;

    [[nodiscard]]
    bool isValid(void) const noexcept;
};

enum class ConditionCode : std::uint8_t {
    EQ = 0x0, // Equal
    NE = 0x1, // Not equal
    CS = 0x2, // Carry set (unsigned greater than or equal)
    CC = 0x3, // Carry clear (unsigned less than)
    MI = 0x4, // Negative
    PL = 0x5, // Nonnegative
    VS = 0x6, // Signed overflow
    VC = 0x7, // No signed overflow
    HI = 0x8, // Unsigned greater than
    LS = 0x9, // Unsigned less than or equal
    GE = 0xA, // Signed greater than or equal
    LT = 0xB, // Signed less than
    GT = 0xC, // Signed greater than
    LE = 0xD, // Signed less than or equal
    AL = 0xE, // Always
    NV = 0xF  // Alternate unconditional encoding in A64
};

struct ConditionOperand {
    ConditionCode code;

    [[nodiscard]]
    bool isValid() const noexcept;
};

using Operand = std::variant<
    RegisterOperand,
    ImmediateOperand,
    ShiftedRegisterOperand,
    ExtendedRegisterOperand,
    MemoryOperand,
    ConditionOperand,
    GuestMemoryOperand,
    GuestRegisterOperand,
    GuestBranchTargetOperand,
    GuestSyscallOperand
>;

[[nodiscard]]
bool isValidOperand(const Operand& operand) noexcept;

}
}

#endif
