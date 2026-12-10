#ifndef IR_INSTRUCTION_READ_REGISTER_HPP
#define IR_INSTRUCTION_READ_REGISTER_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

class IRReadRegisterInstruction final : public IRInstruction {
public:
    IRReadRegisterInstruction(
        IRGuestRegister src,
        IRValue         dst
    )
        : IRInstruction (IRKind::ReadRegister),
          source_       (src),
          destination_  {dst}
    {}

    IRGuestRegister getSourceGuestRegister(void) const noexcept {
        return source_;
    }

    std::span<const IROperand>
    getSources(void) const noexcept override {
        return {};
    }

    std::optional<IRValue>
    getDestination(void) const noexcept override {
        return destination_;
    }

private:
    IRGuestRegister source_;
    IRValue destination_;
};

}
}
#endif