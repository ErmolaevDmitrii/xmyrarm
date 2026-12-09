#ifndef IR_INSTRUCTION_STORE_HPP
#define IR_INSTRUCTION_STORE_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class StoreExtension {
    NONE,
    ZERO,
    SIGN
};

struct StoreParameters {
    IRType         accessType;
    StoreExtension extension;
};

class IRStoreInstruction final : public IRInstruction {
public:
    IRStoreInstruction(
        StoreParameters params,
        IRRegister      dst,
        IROperand       addr
    )
        : IRInstruction (IRKind::Store),
          parameters_   (params),
          operands_     {dst, addr}
    {}

    const StoreParameters&
    getParameters(void) const noexcept {
        return parameters_;
    }

    std::span<const IROperand>
    getSources(void) const noexcept override {
        return operands_;
    }

    std::optional<IRRegister>
    getDestination(void) const noexcept override {
        return std::nullopt;
    }

private:
    StoreParameters          parameters_;
    std::array<IROperand, 2> operands_;
};

}
}
#endif