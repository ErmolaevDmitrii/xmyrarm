#ifndef IR_INSTRUCTION_FLOAT_FUSED_HPP
#define IR_INSTRUCTION_FLOAT_FUSED_HPP

#include <array>

#include "float_rounding_mode.hpp"
#include "ir_instruction.hpp"

namespace xmyrarm::ir {

enum class FloatFusedOp {
    MADD,  // (a * b) + c
    MSUB,  // (a * b) - c
    NMSUB, // -(a * b) + c
    NMADD  // -(a * b) - c
};

struct FloatFusedParameters {
    FloatFusedOp operation;
    IRType type;
    FloatRoundingMode roundingMode;
};

// Each variant performs one fused operation with one rounding.
class IRFloatFusedInstruction final : public IRInstruction {
public:
    IRFloatFusedInstruction(
        FloatFusedParameters params,
        IRValue destination,
        IROperand lhs,
        IROperand rhs,
        IROperand addend
    ) : IRInstruction(IRKind::FloatFused),
        parameters_(params),
        destination_(destination),
        operands_{lhs, rhs, addend}
    {}

    FloatFusedParameters getParameters() const noexcept { return parameters_; }

    std::span<const IROperand> getSources() const noexcept override { return operands_; }

    std::optional<IRValue> getDestination() const noexcept override { return destination_; }

    bool isValid() const noexcept {
        return parameters_.operation >= FloatFusedOp::MADD &&
               parameters_.operation <= FloatFusedOp::NMADD &&
               isFloatType(parameters_.type) && isValidFloatRoundingMode(parameters_.roundingMode) &&
               destination_.type == parameters_.type &&
               getIROperandType(operands_[0]) == parameters_.type &&
               getIROperandType(operands_[1]) == parameters_.type &&
               getIROperandType(operands_[2]) == parameters_.type;
    }

private:
    FloatFusedParameters parameters_;
    IRValue destination_;
    std::array<IROperand, 3> operands_;
};

}

#endif
