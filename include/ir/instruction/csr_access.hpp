#ifndef IR_INSTRUCTION_CSR_ACCESS_HPP
#define IR_INSTRUCTION_CSR_ACCESS_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class CsrOperation {
    READ,
    WRITE,
    SWAP,
    SET_BITS,
    CLEAR_BITS
};

struct CsrParameters {
    CsrOperation operation;
    IRGuestCsr   csr;
};

class IRCsrAccessInstruction final : public IRInstruction {
public:
    IRCsrAccessInstruction(
        CsrParameters params,
        std::optional<IROperand> src,
        std::optional<IRValue>   dst
    )
        : IRInstruction (IRKind::CsrAccess),
          parameters_   (params),
          destination_  (dst)
    {
        if (!src) {
            source_ = std::nullopt;
        }
        else {
            source_ = {*src};
        }
    }

    CsrParameters getParameters(void) const noexcept {
        return parameters_;
    }

    std::span<const IROperand>
    getSources(void) const noexcept override {
        if (!source_) {
            return {};
        }

        return *source_;
    }

    std::optional<IRValue>
    getDestination(void) const noexcept override {
        return destination_;
    }

private:
    CsrParameters                           parameters_;
    std::optional<std::array<IROperand, 1>> source_;
    std::optional<IRValue>                  destination_;
};

}
}
#endif