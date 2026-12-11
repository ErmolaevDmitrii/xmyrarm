#ifndef IR_LIFTER_IR_LIFTER_HPP
#define IR_LIFTER_IR_LIFTER_HPP

#include <expected>
#include <cstdint>

#include "../../instruction.hpp"
#include "ir_block_builder.hpp"

namespace xmyrarm {
namespace ir {
namespace ir_lifter {

enum class IRLiftError {
    InstructionNotImplemented,
    BlockTerminated,
    UnsupportedInstruction,
    InvalidInstruction,
    ArchitectureMismatch
};

using IRLiftResult = std::expected<
    void,
    IRLiftError
>;

class IRLifter {
public:
    virtual ~IRLifter() = default;

    [[nodiscard]]
    virtual IRLiftResult lift(
        const Instruction&   instruction,
        const std::uint64_t& guestInstructionPC,
        IRBlockBuilder&      builder
    ) = 0;
};

}
}
}

#endif