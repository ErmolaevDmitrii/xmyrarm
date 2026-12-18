#ifndef IR_INSTRUCTION_FLOAT_ROUNDING_MODE_HPP
#define IR_INSTRUCTION_FLOAT_ROUNDING_MODE_HPP

namespace xmyrarm::ir {

enum class FloatRoundingMode {
    NEAREST_EVEN,
    TOWARD_ZERO,
    TOWARD_NEGATIVE,
    TOWARD_POSITIVE,
    NEAREST_MAX_MAGNITUDE,
    DYNAMIC
};

constexpr bool isValidFloatRoundingMode(FloatRoundingMode mode) noexcept {
    return mode >= FloatRoundingMode::NEAREST_EVEN && mode <= FloatRoundingMode::DYNAMIC;
}

}

#endif
