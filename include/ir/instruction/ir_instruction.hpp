#ifndef IR_INSTRUCTION_IR_INSTRUCTION_HPP
#define IR_INSTRUCTION_IR_INSTRUCTION_HPP

#include <cstdint>
#include <variant>
#include <span>
#include <optional>

namespace xmyrarm {
namespace ir {

enum class IRType {
    I8 , U8,
    I16, U16,
    I32, U32,
    I64, U64,
    F32
};

constexpr unsigned getIRTypeBitWidth(IRType type) noexcept {
    switch (type) {
        case IRType::I8: case IRType::U8: return 8;
        case IRType::I16: case IRType::U16: return 16;
        case IRType::I32: case IRType::U32: case IRType::F32: return 32;
        case IRType::I64: case IRType::U64: return 64;
    }
    return 0;
}

constexpr bool isFloatType(IRType type) noexcept {
    return type == IRType::F32;
}

enum class CompareOp {
    EQUAL,
    NOTEQUAL,
    LESS,
    LESSEQUAL,
    GREATER,
    GREATEREQUAL
};

struct IRValue {
    std::uint64_t id;
    IRType        type;
};

struct IRImmediate {
    std::uint64_t value;
    IRType        type;
};

enum class IRRegisterClass {
    GENERAL_PURPOSE,
    FLOATING_POINT
};

struct IRGuestRegister {
    std::uint32_t id;
    IRType        type;
    IRRegisterClass registerClass = IRRegisterClass::GENERAL_PURPOSE;

    constexpr bool hasValidType() const noexcept {
        switch (registerClass) {
            case IRRegisterClass::GENERAL_PURPOSE:
                return getIRTypeBitWidth(type) != 0 && !isFloatType(type);
            case IRRegisterClass::FLOATING_POINT:
                return isFloatType(type);
        }
        return false;
    }
};

struct IRGuestCsr {
    std::uint32_t address;
    IRType        type;
};

using IROperand = std::variant<
    IRValue,
    IRImmediate
>;

constexpr IRType getIROperandType(const IROperand& operand) noexcept {
    return std::visit([](const auto& value) { return value.type; }, operand);
}

enum class IRKind : uint8_t {
    ReadRegister,
    WriteRegister,
    CsrAccess,
    Arithmetic,
    Logic,
    Shift,
    Compare,
    Branch,
    Jump,
    Load,
    Store,
    System,
    BitManipulation,
    FloatArithmetic,
    FloatFused,
    FloatSign,
    FloatMinMax,
    FloatCompare,
    FloatConvert,
    FloatClassify,
    Bitcast
};

class IRInstruction {
public:
    virtual ~IRInstruction() = default;

    [[nodiscard]]
    virtual std::span<const IROperand> getSources(void) const noexcept = 0;

    [[nodiscard]]
    virtual std::optional<IRValue> getDestination(void) const noexcept = 0;

    [[nodiscard]]
    bool hasDestination(void) const noexcept {
        return getDestination().has_value();
    }

    [[nodiscard]]
    virtual bool isTerminator(void) const noexcept {
        switch (kind_) {
            case IRKind::Branch:
            case IRKind::Jump:
                return true;
            default:
                return false;
        }
    }

    IRKind kind(void) const noexcept {
        return kind_;
    }

    [[nodiscard]]
    std::uint64_t getGuestPC() const noexcept {
        return guestPC_;
    }

protected:
    explicit IRInstruction(IRKind kind) noexcept
        : kind_(kind) {}

    IRInstruction& operator=(const IRInstruction&) = default;

private:
    friend class IRBasicBlock;

    IRKind kind_;
    std::uint64_t guestPC_ = 0;
};

}
}
#endif
