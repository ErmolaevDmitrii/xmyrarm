#ifndef IR_INSTRUCTION_LOGIC_HPP
#define IR_INSTRUCTION_LOGIC_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class LogicOp {
    AND,
    OR,
    XOR,
    AND_NOT,
    OR_NOT,
    XNOR
};

class IRLogicInstruction final : public IRInstruction {
public:
    IRLogicInstruction(
        LogicOp    op,
        IRValue    dst,
        IROperand  lhs,
        IROperand  rhs
    )
        : IRInstruction (IRKind::Logic),
          operation_    (op),
          destination_  (dst),
          operands_     {lhs, rhs}
    {}

    LogicOp getOperation(void) const noexcept {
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
    LogicOp                  operation_;
    IRValue                  destination_;
    std::array<IROperand, 2> operands_;
};

}
}
#endif
