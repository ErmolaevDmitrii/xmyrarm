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
    // TODO need to be extended
};

class IRArithmeticInstruction final : public IRInstruction {
public:
    IRArithmeticInstruction(
        ArithmeticOp op,
        IRRegister   dst,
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

    std::optional<IRRegister>
    getDestination(void) const noexcept override {
        return destination_;
    }

private:
    ArithmeticOp             operation_;
    IRRegister               destination_;
    std::array<IROperand, 2> operands_;
};

}
}
#endif