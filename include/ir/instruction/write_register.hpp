#ifndef IR_INSTRUCTION_WRITE_REGISTER_HPP
#define IR_INSTRUCTION_WRITE_REGISTER_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

class IRWriteRegisterInstruction final : public IRInstruction {
public:
    IRWriteRegisterInstruction(
        IRValue         src,
        IRGuestRegister dst
    )
        : IRInstruction (IRKind::WriteRegister),
          destination_  (dst),
          source_       {src}
    {}

    IRGuestRegister getDestinationGuestRegister(void) const noexcept {
        return destination_;
    }

    std::span<const IROperand>
    getSources(void) const noexcept override {
        return source_;
    }

    std::optional<IRValue>
    getDestination(void) const noexcept override {
        return std::nullopt;
    }

private:
    IRGuestRegister          destination_;
    std::array<IROperand, 1> source_;
};

}
}
#endif