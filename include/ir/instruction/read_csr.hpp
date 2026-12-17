#ifndef IR_INSTRUCTION_READ_CSR_HPP
#define IR_INSTRUCTION_READ_CSR_HPP

#include <array>
#include <span>
#include <optional>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

class IRReadCsrInstruction final : public IRInstruction {
public:
    IRReadCsrInstruction(
        IRGuestCsr src,
        IRValue    dst
    )
        : IRInstruction (IRKind::ReadCsr),
          source_       (src),
          destination_  {dst}
    {}

    IRGuestCsr getSourceGuestCsr(void) const noexcept {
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
    IRGuestCsr source_;
    IRValue    destination_;
};

}
}
#endif