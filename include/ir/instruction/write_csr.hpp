#ifndef IR_INSTRUCTION_WRITE_CSR_HPP
#define IR_INSTRUCTION_WRITE_CSR_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

class IRWriteCsrInstruction final : public IRInstruction {
public:
    IRWriteCsrInstruction(
        IRValue    src,
        IRGuestCsr dst
    )
        : IRInstruction (IRKind::WriteCsr),
          destination_  (dst),
          source_       {src}
    {}

    IRGuestCsr getDestinationGuestCsr(void) const noexcept {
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
    IRGuestCsr               destination_;
    std::array<IROperand, 1> source_;
};

}
}
#endif