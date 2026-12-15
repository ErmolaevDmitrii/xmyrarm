#ifndef IR_INSTRUCTION_SHIFT_HPP
#define IR_INSTRUCTION_SHIFT_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class ShiftDirection {
    LEFT,
    RIGHT,
};

enum class ShiftType {
    LOGICAL,
    ARITHMETIC,
    ROTATE
};

struct ShiftParameters {
    ShiftDirection direction;
    ShiftType      type;
};

class IRShiftInstruction final : public IRInstruction {
public:
    IRShiftInstruction(
        ShiftParameters params,
        IRValue         dst,
        IROperand       lhs,
        IROperand       rhs
    )
        : IRInstruction (IRKind::Shift),
          parameters_   (params),
          destination_  (dst),
          operands_     {lhs, rhs}
    {}

    ShiftParameters getParameters(void) const noexcept {
        return parameters_;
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
    ShiftParameters          parameters_;
    IRValue                  destination_;
    std::array<IROperand, 2> operands_;
};

}
}
#endif
