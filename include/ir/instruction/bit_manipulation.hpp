#ifndef IR_INSTRUCTION_BIT_MANIPULATION_HPP
#define IR_INSTRUCTION_BIT_MANIPULATION_HPP

#include <array>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class BitManipulationOp {
    COUNT_LEADING_ZEROS,
    COUNT_TRAILING_ZEROS,
    POPULATION_COUNT,
    SIGN_EXTEND_BYTE,
    SIGN_EXTEND_HALFWORD,
    ZERO_EXTEND_HALFWORD,
    OR_COMBINE_BYTES,
    REVERSE_BYTES
};

class IRBitManipulationInstruction final : public IRInstruction {
public:
    IRBitManipulationInstruction(
        BitManipulationOp op,
        IRValue dst,
        IROperand source
    ) :  IRInstruction (IRKind::BitManipulation),
         operation_    (op),
         destination_  (dst),
         operands_     {source}
    {}

    BitManipulationOp getOperation() const noexcept {
        return operation_;
    }

    std::span<const IROperand> getSources() const noexcept override {
        return operands_;
    }

    std::optional<IRValue> getDestination() const noexcept override {
        return destination_;
    }

private:
    BitManipulationOp operation_;
    IRValue destination_;
    std::array<IROperand, 1> operands_;
};

}
}

#endif
