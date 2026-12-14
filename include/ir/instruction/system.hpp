#ifndef IR_INSTRUCTION_SYSTEM_HPP
#define IR_INSTRUCTION_SYSTEM_HPP

#include <array>

#include "ir_instruction.hpp"

namespace xmyrarm {
namespace ir {

enum class SystemOp {
    LOAD_IMMEDIATE,
    ENVIRONMENT_CALL
};

class IRSystemInstruction final : public IRInstruction {
public:
    IRSystemInstruction(IRValue dst, IRImmediate value)
        : IRInstruction(IRKind::System),
          operation_   (SystemOp::LOAD_IMMEDIATE),
          destination_ (dst),
          operands_    {value}
    {}

    IRSystemInstruction(IRImmediate instructionPC, IRImmediate resumePC)
        : IRInstruction(IRKind::System),
          operation_   (SystemOp::ENVIRONMENT_CALL),
          operands_    {instructionPC, resumePC}
    {}

    SystemOp getOperation(void) const noexcept {
        return operation_;
    }

    std::span<const IROperand> getSources(void) const noexcept override {
        return std::span{operands_}.first(operation_ == SystemOp::LOAD_IMMEDIATE ? 1 : 2);
    }

    std::optional<IRValue> getDestination(void) const noexcept override {
        return destination_;
    }

    bool isTerminator(void) const noexcept override {
        return operation_ == SystemOp::ENVIRONMENT_CALL;
    }

private:
    SystemOp                   operation_;
    std::optional<IRValue>     destination_;
    std::array<IROperand, 2>   operands_;
};

}
}

#endif
