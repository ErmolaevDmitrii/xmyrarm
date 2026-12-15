#ifndef IR_INSTRUCTION_ARITHMETIC_HPP
#define IR_INSTRUCTION_ARITHMETIC_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class ArithmeticOp {
    ADD,
    SUB,
    MUL,
    MUL_HIGH_SIGNED,
    MUL_HIGH_SIGNED_UNSIGNED,
    MUL_HIGH_UNSIGNED,
    SDIV,
    UDIV,
    SREM,
    UREM,
    SMIN,
    UMIN,
    SMAX,
    UMAX
};

class IRArithmeticInstruction final : public IRInstruction {
public:
    IRArithmeticInstruction(
        ArithmeticOp op,
        IRValue      dst,
        IROperand    lhs,
        IROperand    rhs
    )
        : IRInstruction (IRKind::Arithmetic),
          operation_    (op),
          destination_  (dst),
          operands_     {lhs, rhs}
    {}

    ArithmeticOp getOperation(void) const noexcept {
        return operation_;
    }

    std::span<const IROperand>
    getSources(void) const noexcept override {
        return operands_;
    }

    std::optional<IRValue>
    getDestination(void) const noexcept override {
        return destination_;
    }

private:
    ArithmeticOp             operation_;
    IRValue                  destination_;
    std::array<IROperand, 2> operands_;
};

}
}
#endif
