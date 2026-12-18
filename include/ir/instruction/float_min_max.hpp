#ifndef IR_INSTRUCTION_FLOAT_MIN_MAX_HPP
#define IR_INSTRUCTION_FLOAT_MIN_MAX_HPP

#include <array>

#include "ir_instruction.hpp"

namespace xmyrarm::ir {

enum class FloatMinMaxOp {
    MIN,
    MAX
};

struct FloatMinMaxParameters {
    FloatMinMaxOp operation;
    IRType type;
};

// A lone NaN yields the numeric operand. Negative zero compares below positive zero.
class IRFloatMinMaxInstruction final : public IRInstruction {
public:
    IRFloatMinMaxInstruction(
        FloatMinMaxParameters params,
        IRValue destination,
        IROperand lhs,
        IROperand rhs
    ) : IRInstruction(IRKind::FloatMinMax),
        parameters_(params),
        destination_(destination),
        operands_{lhs, rhs}
    {}

    FloatMinMaxParameters getParameters() const noexcept { return parameters_; }

    std::span<const IROperand> getSources() const noexcept override { return operands_; }

    std::optional<IRValue> getDestination() const noexcept override { return destination_; }

    bool isValid() const noexcept {
        return (parameters_.operation == FloatMinMaxOp::MIN || parameters_.operation == FloatMinMaxOp::MAX) &&
               isFloatType(parameters_.type) && destination_.type == parameters_.type &&
               getIROperandType(operands_[0]) == parameters_.type &&
               getIROperandType(operands_[1]) == parameters_.type;
    }

private:
    FloatMinMaxParameters parameters_;
    IRValue destination_;
    std::array<IROperand, 2> operands_;
};

}

#endif
