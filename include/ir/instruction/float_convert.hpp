#ifndef IR_INSTRUCTION_FLOAT_CONVERT_HPP
#define IR_INSTRUCTION_FLOAT_CONVERT_HPP

#include <array>

#include "float_rounding_mode.hpp"
#include "ir_instruction.hpp"

namespace xmyrarm::ir {

struct FloatConvertParameters {
    IRType sourceType;
    IRType destinationType;
    FloatRoundingMode roundingMode;
};

class IRFloatConvertInstruction final : public IRInstruction {
public:
    IRFloatConvertInstruction(
        FloatConvertParameters params,
        IRValue destination,
        IROperand source
    ) : IRInstruction(IRKind::FloatConvert),
        parameters_(params),
        destination_(destination),
        operands_{source}
    {}

    FloatConvertParameters getParameters() const noexcept { return parameters_; }

    std::span<const IROperand> getSources() const noexcept override { return operands_; }

    std::optional<IRValue> getDestination() const noexcept override { return destination_; }

    bool isValid() const noexcept {
        const auto [sourceType, destinationType, roundingMode] = parameters_;
        const bool floatToInteger = isFloatType(sourceType) &&
                                    (destinationType == IRType::I32 || destinationType == IRType::U32);
        const bool integerToFloat = isFloatType(destinationType) &&
                                    (sourceType == IRType::I32 || sourceType == IRType::U32);
        return (floatToInteger || integerToFloat) && isValidFloatRoundingMode(roundingMode) &&
               getIROperandType(operands_[0]) == sourceType && destination_.type == destinationType;
    }

private:
    FloatConvertParameters parameters_;
    IRValue destination_;
    std::array<IROperand, 1> operands_;
};

}

#endif
