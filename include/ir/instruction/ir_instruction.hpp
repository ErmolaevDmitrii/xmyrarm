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

struct IRRegister {
    std::uint64_t id;
    IRType        type;
};

struct IRImmediate {
    std::uint64_t value;
    IRType        type;
};

using IROperand = std::variant<
    IRRegister,
    IRImmediate
>;

enum class IRKind : uint8_t {
    Arithmetic,
    Logic,
    Shift,
    Branch,
    Jump,
    Load,
    Store,
    // TODO other types, only limited essentials are represented
};

class IRInstruction {
public:
    virtual ~IRInstruction() = default;

    [[nodiscard]]
    virtual std::span<const IROperand> getSources(void) const noexcept = 0;

    [[nodiscard]]
    virtual std::optional<IRRegister> getDestination(void) const noexcept = 0;

    IRKind kind(void) const noexcept {
        return kind_;
    }

protected:
    explicit IRInstruction(IRKind kind) noexcept
        : kind_(kind) {}

    IRInstruction& operator=(const IRInstruction&) = default;

private:
    IRKind kind_;
};

}
}
#endif