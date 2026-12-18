#ifndef IR_INSTRUCTION_FLOAT_SIGN_HPP
#define IR_INSTRUCTION_FLOAT_SIGN_HPP

#include <array>

#include "ir_instruction.hpp"

namespace xmyrarm::ir {

enum class FloatSignOp {
    COPY,
    NEGATE,
    XOR
};

struct FloatSignParameters {
    FloatSignOp operation;
    IRType type;
};

// The first operand supplies every bit except the sign.
class IRFloatSignInstruction final : public IRInstruction {
public:
    IRFloatSignInstruction(
        FloatSignParameters params,
        IRValue destination,
        IROperand magnitude,
        IROperand sign
    ) : IRInstruction(IRKind::FloatSign),
        parameters_(params),
        destination_(destination),
        operands_{magnitude, sign}
    {}

    FloatSignParameters getParameters() const noexcept { return parameters_; }

    std::span<const IROperand> getSources() const noexcept override { return operands_; }

    std::optional<IRValue> getDestination() const noexcept override { return destination_; }

    bool isValid() const noexcept {
        return parameters_.operation >= FloatSignOp::COPY &&
               parameters_.operation <= FloatSignOp::XOR &&
               isFloatType(parameters_.type) && destination_.type == parameters_.type &&
               getIROperandType(operands_[0]) == parameters_.type &&
               getIROperandType(operands_[1]) == parameters_.type;
    }

private:
    FloatSignParameters parameters_;
    IRValue destination_;
    std::array<IROperand, 2> operands_;
};

}

#endif
