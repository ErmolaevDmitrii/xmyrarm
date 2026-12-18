#ifndef IR_INSTRUCTION_BITCAST_HPP
#define IR_INSTRUCTION_BITCAST_HPP

#include <array>

#include "ir_instruction.hpp"

namespace xmyrarm::ir {

struct BitcastParameters {
    IRType sourceType;
    IRType destinationType;
};

class IRBitcastInstruction final : public IRInstruction {
public:
    IRBitcastInstruction(
        BitcastParameters params,
        IRValue destination,
        IROperand source
    ) : IRInstruction(IRKind::Bitcast),
        parameters_(params),
        destination_(destination),
        operands_{source}
    {}

    BitcastParameters getParameters() const noexcept { return parameters_; }

    std::span<const IROperand> getSources() const noexcept override { return operands_; }

    std::optional<IRValue> getDestination() const noexcept override { return destination_; }

    bool isValid() const noexcept {
        const auto [sourceType, destinationType] = parameters_;
        const auto width = getIRTypeBitWidth(sourceType);
        return width != 0 && width == getIRTypeBitWidth(destinationType) &&
               getIROperandType(operands_[0]) == sourceType && destination_.type == destinationType;
    }

private:
    BitcastParameters parameters_;
    IRValue destination_;
    std::array<IROperand, 1> operands_;
};

}

#endif
