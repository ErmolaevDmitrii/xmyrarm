#ifndef IR_INSTRUCTION_COMPARE_HPP
#define IR_INSTRUCTION_COMPARE_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class CompareOp {
    EQUAL,
    NOTEQUAL,
    LESS,
    LESSEQUAL,
    GREATER,
    GREATEREQUAL
};

class IRCompareInstruction final : public IRInstruction {
public:
    IRCompareInstruction(
        CompareOp op,
        IRValue   dst,
        IROperand lhs,
        IROperand rhs
    )
        : IRInstruction (IRKind::Compare),
          operation_    (op),
          destination_  (dst),
          operands_     {lhs, rhs}
    {}

    CompareOp getOperation(void) const noexcept {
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
    CompareOp                operation_;
    IRValue                  destination_;
    std::array<IROperand, 2> operands_;
};

}
}
#endif