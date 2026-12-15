#ifndef IR_INSTRUCTION_JUMP_HPP
#define IR_INSTRUCTION_JUMP_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

struct IRJumpLink {
    IRGuestRegister destination;
    IRValue         returnAddress;
};

class IRJumpInstruction final : public IRInstruction {
public:
    IRJumpInstruction(
        IROperand                 target,
        std::optional<IRJumpLink> link = std::nullopt
    )
        : IRInstruction (IRKind::Jump),
          operands_     {target}
    {
        if (link) {
            operands_[1] = link->returnAddress;
            linkRegister_ = link->destination;
        }
    }

    std::span<const IROperand>
    getSources(void) const noexcept override {
        return std::span{operands_}.first(linkRegister_ ? 2 : 1);
    }

    std::optional<IRValue>
    getDestination(void) const noexcept override {
        return std::nullopt;
    }

    std::optional<IRGuestRegister> getLinkRegister() const noexcept {
        return linkRegister_;
    }

private:
    std::array<IROperand, 2>       operands_;
    std::optional<IRGuestRegister> linkRegister_;
};

}
}
#endif
