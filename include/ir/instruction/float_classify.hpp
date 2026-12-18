#ifndef IR_INSTRUCTION_FLOAT_CLASSIFY_HPP
#define IR_INSTRUCTION_FLOAT_CLASSIFY_HPP

#include <array>

#include "ir_instruction.hpp"

namespace xmyrarm::ir {

struct FloatClassifyParameters {
    IRType type;
};

// Bits 0 through 9 classify negative infinity, normal, subnormal, and zero,
// then positive zero, subnormal, normal, and infinity, then signaling and quiet NaN.
class IRFloatClassifyInstruction final : public IRInstruction {
public:
    IRFloatClassifyInstruction(
        FloatClassifyParameters params,
        IRValue destination,
        IROperand source
    ) : IRInstruction(IRKind::FloatClassify),
        parameters_(params),
        destination_(destination),
        operands_{source}
    {}

    FloatClassifyParameters getParameters() const noexcept { return parameters_; }

    std::span<const IROperand> getSources() const noexcept override { return operands_; }

    std::optional<IRValue> getDestination() const noexcept override { return destination_; }

    bool isValid() const noexcept {
        return isFloatType(parameters_.type) && destination_.type == IRType::U32 &&
               getIROperandType(operands_[0]) == parameters_.type;
    }

private:
    FloatClassifyParameters parameters_;
    IRValue destination_;
    std::array<IROperand, 1> operands_;
};

}

#endif
