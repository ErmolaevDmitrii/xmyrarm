#ifndef IR_INSTRUCTION_BRANCH_HPP
#define IR_INSTRUCTION_BRANCH_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class BranchConditionFunction {
    EQUAL,
    NOTEQUAL,
    LESS,
    LESSEQUAL,
    GREATER,
    GREATEREQUAL
};

struct BranchParameters {
    BranchConditionFunction condition;
    IROperand               takenTarget;
    IROperand               notTakenTarget;
};

class IRBranchInstruction final : public IRInstruction {
public:
    IRBranchInstruction(
        BranchParameters params,
        IROperand lhs,
        IROperand rhs
    )
        : IRInstruction (IRKind::Branch),
          parameters_   (params),
          operands_     {lhs, rhs, params.takenTarget, params.notTakenTarget}
    {}

    const BranchParameters&
    getParameters(void) const noexcept {
        return parameters_;
    }

    std::span<const IROperand>
    getSources(void) const noexcept override {
        return operands_;
    }

    std::optional<IRValue>
    getDestination(void) const noexcept override {
        return std::nullopt;
    }

private:
    BranchParameters parameters_;
    std::array<IROperand, 4> operands_;
};

}
}
#endif