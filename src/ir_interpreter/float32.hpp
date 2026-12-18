#ifndef XMYRARM_INTERPRETER_FLOAT32_HPP
#define XMYRARM_INTERPRETER_FLOAT32_HPP

#include <cstdint>

#include "ir/ir_instruction.hpp"

namespace xmyrarm::interpreter::float32 {

struct Result {
    std::uint32_t bits;
    std::uint8_t flags;
};

Result arithmetic(ir::FloatArithmeticOp operation, ir::FloatRoundingMode rounding,
                  std::uint32_t lhs, std::uint32_t rhs);
Result fused(ir::FloatFusedOp operation, ir::FloatRoundingMode rounding,
             std::uint32_t lhs, std::uint32_t rhs, std::uint32_t addend);
Result convert(ir::FloatConvertParameters parameters, ir::FloatRoundingMode rounding,
               std::uint32_t bits);
Result sign(ir::FloatSignOp operation, std::uint32_t magnitude, std::uint32_t source) noexcept;
Result minMax(ir::FloatMinMaxOp operation, std::uint32_t lhs, std::uint32_t rhs) noexcept;
Result compare(ir::CompareOp condition, bool signaling, std::uint32_t lhs, std::uint32_t rhs) noexcept;
Result classify(std::uint32_t bits) noexcept;

}

#endif
