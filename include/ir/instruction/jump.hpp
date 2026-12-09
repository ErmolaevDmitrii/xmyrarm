#ifndef IR_INSTRUCTION_JUMP_HPP
#define IR_INSTRUCTION_JUMP_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

class IRJumpInstruction final : public IRInstruction {
public:
    IRJumpInstruction(
        IROperand target
    )
        : IRInstruction (IRKind::Jump),
          operands_     {target}
    {}

    std::span<const IROperand>
    getSources(void) const noexcept override {
        return operands_;
    }

    std::optional<IRRegister>
    getDestination(void) const noexcept override {
        return std::nullopt;
    }

private:
    std::array<IROperand, 1> operands_;
};

}
}
#endif