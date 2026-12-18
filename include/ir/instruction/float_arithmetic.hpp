#ifndef IR_INSTRUCTION_FLOAT_ARITHMETIC_HPP
#define IR_INSTRUCTION_FLOAT_ARITHMETIC_HPP

#include <array>
#include <cstddef>

#include "float_rounding_mode.hpp"
#include "ir_instruction.hpp"

namespace xmyrarm::ir {

enum class FloatArithmeticOp {
    ADD,
    SUB,
    MUL,
    DIV,
    SQRT
};

struct FloatArithmeticParameters {
    FloatArithmeticOp operation;
    IRType type;
    FloatRoundingMode roundingMode;
};

class IRFloatArithmeticInstruction final : public IRInstruction {
public:
    IRFloatArithmeticInstruction(
        FloatArithmeticParameters params,
        IRValue destination,
        IROperand lhs,
        std::optional<IROperand> rhs = std::nullopt
    ) : IRInstruction(IRKind::FloatArithmetic),
        parameters_(params),
        destination_(destination),
        operands_{lhs, rhs.value_or(IROperand{})},
        sourceCount_(rhs ? 2 : 1)
    {}

    FloatArithmeticParameters getParameters() const noexcept { return parameters_; }

    std::span<const IROperand> getSources() const noexcept override {
        return std::span{operands_}.first(sourceCount_);
    }

    std::optional<IRValue> getDestination() const noexcept override { return destination_; }

    bool isValid() const noexcept {
        const auto [operation, type, roundingMode] = parameters_;
        return operation >= FloatArithmeticOp::ADD && operation <= FloatArithmeticOp::SQRT &&
               sourceCount_ == (operation == FloatArithmeticOp::SQRT ? 1u : 2u) &&
               isFloatType(type) && isValidFloatRoundingMode(roundingMode) &&
               destination_.type == type && getIROperandType(operands_[0]) == type &&
               (sourceCount_ == 1 || getIROperandType(operands_[1]) == type);
    }

private:
    FloatArithmeticParameters parameters_;
    IRValue destination_;
    std::array<IROperand, 2> operands_;
    std::size_t sourceCount_;
};

}

#endif
