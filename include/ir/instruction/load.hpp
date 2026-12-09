#ifndef IR_INSTRUCTION_LOAD_HPP
#define IR_INSTRUCTION_LOAD_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class LoadExtension {
    NONE,
    ZERO,
    SIGN
};

struct LoadParameters {
    IRType        accessType;
    LoadExtension extension;
};

class IRLoadInstruction final : public IRInstruction {
public:
    IRLoadInstruction(
        LoadParameters params,
        IRRegister     dst,
        IROperand      addr
    )
        : IRInstruction (IRKind::Load),
          parameters_   (params),
          destination_  (dst),
          address_      {addr}
    {}

    LoadParameters getParameters(void) const noexcept {
        return parameters_;
    }

    std::span<const IROperand>
    getSources(void) const noexcept override {
        return address_;
    }

    std::optional<IRRegister>
    getDestination(void) const noexcept override {
        return destination_;
    }

private:
    LoadParameters           parameters_;
    IRRegister               destination_;
    std::array<IROperand, 1> address_;
};

}
}
#endif