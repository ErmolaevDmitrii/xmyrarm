#ifndef IR_INSTRUCTION_FLOAT_COMPARE_HPP
#define IR_INSTRUCTION_FLOAT_COMPARE_HPP

#include <array>

#include "ir_instruction.hpp"

namespace xmyrarm::ir {

struct FloatCompareParameters {
    CompareOp condition;
    IRType type;
    bool signaling; // Raise invalid for any NaN when true, or only signaling NaNs when false.
};

class IRFloatCompareInstruction final : public IRInstruction {
public:
    IRFloatCompareInstruction(
        FloatCompareParameters params,
        IRValue destination,
        IROperand lhs,
        IROperand rhs
    ) : IRInstruction(IRKind::FloatCompare),
        parameters_(params),
        destination_(destination),
        operands_{lhs, rhs}
    {}

    FloatCompareParameters getParameters() const noexcept { return parameters_; }

    std::span<const IROperand> getSources() const noexcept override { return operands_; }

    std::optional<IRValue> getDestination() const noexcept override { return destination_; }

    bool isValid() const noexcept {
        return (parameters_.condition == CompareOp::EQUAL || parameters_.condition == CompareOp::LESS ||
                parameters_.condition == CompareOp::LESSEQUAL) &&
               isFloatType(parameters_.type) && destination_.type == IRType::U32 &&
               getIROperandType(operands_[0]) == parameters_.type &&
               getIROperandType(operands_[1]) == parameters_.type;
    }

private:
    FloatCompareParameters parameters_;
    IRValue destination_;
    std::array<IROperand, 2> operands_;
};

}

#endif
