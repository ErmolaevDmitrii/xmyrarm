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
    I64, U64
};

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

struct IRGuestRegister {
    std::uint32_t id;
    IRType        type;
};

struct IRGuestCsr {
    std::uint32_t address;
    IRType        type;
};

using IROperand = std::variant<
    IRValue,
    IRImmediate
>;

enum class IRKind : uint8_t {
    ReadRegister,
    WriteRegister,
    ReadCsr,
    WriteCsr,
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
    // TODO other types, only limited essentials are represented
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
