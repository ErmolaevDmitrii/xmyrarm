#include "float32.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <utility>

namespace xmyrarm::interpreter::float32 {
namespace {

using Rounding = ir::FloatRoundingMode;

constexpr std::uint32_t signBit = 0x80000000u;
constexpr std::uint32_t exponentMask = 0x7f800000u;
constexpr std::uint32_t fractionMask = 0x007fffffu;
constexpr std::uint32_t hiddenBit = 0x00800000u;
constexpr std::uint32_t quietBit = 0x00400000u;
constexpr std::uint32_t canonicalNaN = 0x7fc00000u;
constexpr std::uint8_t invalidFlag = 0x10;
constexpr std::uint8_t divideByZeroFlag = 0x08;
constexpr std::uint8_t overflowFlag = 0x04;
constexpr std::uint8_t underflowFlag = 0x02;
constexpr std::uint8_t inexactFlag = 0x01;

bool isNaN(std::uint32_t bits) noexcept {
    return (bits & exponentMask) == exponentMask && (bits & fractionMask) != 0;
}

bool isSignalingNaN(std::uint32_t bits) noexcept {
    return isNaN(bits) && (bits & quietBit) == 0;
}

bool isInfinity(std::uint32_t bits) noexcept {
    return (bits & ~signBit) == exponentMask;
}

bool isZero(std::uint32_t bits) noexcept {
    return (bits & ~signBit) == 0;
}

bool isNegative(std::uint32_t bits) noexcept {
    return (bits & signBit) != 0;
}

std::uint32_t withSign(std::uint32_t bits, bool negative) noexcept {
    return negative ? bits | signBit : bits;
}

std::uint32_t orderedKey(std::uint32_t bits) noexcept {
    return isNegative(bits) ? ~bits : bits ^ signBit;
}

struct Finite {
    std::uint32_t significand;
    int exponent; // value magnitude = significand * 2^exponent
};

Finite unpack(std::uint32_t bits) noexcept {
    const auto exponent = static_cast<int>((bits & exponentMask) >> 23);
    const auto fraction = bits & fractionMask;
    return exponent == 0 ? Finite{fraction, -149} : Finite{fraction | hiddenBit, exponent - 150};
}

Finite normalize(Finite value) noexcept {
    const int shift = 24 - static_cast<int>(std::bit_width(value.significand));
    return {value.significand << shift, value.exponent - shift};
}

// Keep the guard and round bits and fold all remaining discarded bits into the sticky bit.
std::uint64_t shiftRightJam(std::uint64_t bits, unsigned shift) noexcept {
    if (shift == 0) {
        return bits;
    }
    if (shift >= 64) {
        return bits != 0;
    }
    return (bits >> shift) | ((bits << (64 - shift)) != 0);
}

bool increment(Rounding rounding, bool negative, std::uint64_t extended) noexcept {
    const auto discarded = extended & 7;
    switch (rounding) {
        case Rounding::NEAREST_EVEN:
            return discarded > 4 || (discarded == 4 && (extended & 8) != 0);
        case Rounding::NEAREST_MAX_MAGNITUDE:
            return discarded >= 4;
        case Rounding::TOWARD_ZERO:
            return false;
        case Rounding::TOWARD_NEGATIVE:
            return negative && discarded != 0;
        case Rounding::TOWARD_POSITIVE:
            return !negative && discarded != 0;
        case Rounding::DYNAMIC:
            std::unreachable();
    }
    std::unreachable();
}

// extended holds a normalized 24-bit significand followed by guard, round and sticky bits.
Result roundBinary32(bool negative, int exponent, std::uint64_t extended, Rounding rounding) noexcept {
    constexpr int minimumExponent = -126;
    constexpr int maximumExponent = 127;
    bool tiny = false;
    if (exponent < minimumExponent) {
        // Tininess after rounding uses the precision of binary32 with an unbounded exponent.
        tiny = exponent < minimumExponent - 1 ||
               (extended >> 3) + increment(rounding, negative, extended) < (2u * hiddenBit);
        extended = shiftRightJam(extended, static_cast<unsigned>(minimumExponent - exponent));
        exponent = minimumExponent;
    }

    const bool inexact = (extended & 7) != 0;
    auto significand = static_cast<std::uint32_t>(extended >> 3) + increment(rounding, negative, extended);
    if (significand == 2u * hiddenBit) {
        significand >>= 1;
        ++exponent;
    }
    if (exponent > maximumExponent) {
        const bool infinity = rounding == Rounding::NEAREST_EVEN ||
                              rounding == Rounding::NEAREST_MAX_MAGNITUDE ||
                              (rounding == Rounding::TOWARD_NEGATIVE && negative) ||
                              (rounding == Rounding::TOWARD_POSITIVE && !negative);
        return {withSign(infinity ? exponentMask : exponentMask - 1, negative), overflowFlag | inexactFlag};
    }

    const auto biasedExponent = significand >= hiddenBit ? static_cast<std::uint32_t>(exponent + 127) : 0u;
    const auto bits = (biasedExponent << 23) | (significand & fractionMask);
    const auto flags = static_cast<std::uint8_t>(inexact ? inexactFlag | (tiny ? underflowFlag : 0) : 0);
    return {withSign(bits, negative), flags};
}

// Fixed-point magnitude with a low bit of 2^-298, the smallest nonzero binary32 product.
// Nine 64-bit words also hold the largest product and an aligned binary32 addend.
class Magnitude {
public:
    static constexpr int lowExponent = -298;

    Magnitude(std::uint64_t significand, int exponent) noexcept {
        const auto offset = static_cast<unsigned>(exponent - lowExponent);
        const auto word = offset / 64;
        const auto shift = offset % 64;
        words_[word] = significand << shift;
        if (shift != 0 && word + 1 < words_.size()) {
            words_[word + 1] = significand >> (64 - shift);
        }
    }

    bool operator<(const Magnitude& rhs) const noexcept {
        for (auto i = words_.size(); i != 0; --i) {
            if (words_[i - 1] != rhs.words_[i - 1]) {
                return words_[i - 1] < rhs.words_[i - 1];
            }
        }
        return false;
    }

    void add(const Magnitude& rhs) noexcept {
        bool carry = false;
        for (std::size_t i = 0; i < words_.size(); ++i) {
            const auto sum = words_[i] + rhs.words_[i];
            const auto total = sum + carry;
            carry = sum < words_[i] || total < sum;
            words_[i] = total;
        }
    }

    void subtract(const Magnitude& rhs) noexcept {
        bool borrow = false;
        for (std::size_t i = 0; i < words_.size(); ++i) {
            const auto difference = words_[i] - rhs.words_[i];
            const auto total = difference - borrow;
            borrow = words_[i] < rhs.words_[i] || total > difference;
            words_[i] = total;
        }
    }

    int highestBit() const noexcept {
        for (auto i = words_.size(); i != 0; --i) {
            if (words_[i - 1] != 0) {
                return static_cast<int>((i - 1) * 64 + std::bit_width(words_[i - 1]) - 1);
            }
        }
        return -1;
    }

    std::uint64_t normalizedBits(int highest) const noexcept {
        if (highest <= 26) {
            return words_[0] << (26 - highest);
        }

        const auto offset = static_cast<unsigned>(highest - 26);
        const auto word = offset / 64;
        const auto shift = offset % 64;
        auto result = words_[word] >> shift;
        if (shift != 0 && word + 1 < words_.size()) {
            result |= words_[word + 1] << (64 - shift);
        }

        bool sticky = shift != 0 && (words_[word] << (64 - shift)) != 0;
        for (std::size_t i = 0; i < word; ++i) {
            sticky |= words_[i] != 0;
        }
        return result | sticky;
    }

private:
    std::array<std::uint64_t, 9> words_{};
};

Result roundMagnitude(const Magnitude& magnitude, bool negative, Rounding rounding) noexcept {
    const int highest = magnitude.highestBit();
    if (highest < 0) {
        return {withSign(0, negative), 0};
    }
    return roundBinary32(negative, highest + Magnitude::lowExponent, magnitude.normalizedBits(highest), rounding);
}

Result addMagnitudes(Magnitude lhs, Magnitude rhs, bool negativeLhs, bool negativeRhs, Rounding rounding) noexcept {
    if (negativeLhs == negativeRhs) {
        lhs.add(rhs);
        return roundMagnitude(lhs, negativeLhs, rounding);
    }
    if (lhs < rhs) {
        std::swap(lhs, rhs);
        negativeLhs = negativeRhs;
    }
    lhs.subtract(rhs);
    if (lhs.highestBit() < 0) {
        return {withSign(0, rounding == Rounding::TOWARD_NEGATIVE), 0};
    }
    return roundMagnitude(lhs, negativeLhs, rounding);
}

Result add(std::uint32_t lhs, std::uint32_t rhs, Rounding rounding) noexcept {
    if (isInfinity(lhs) || isInfinity(rhs)) {
        if (isInfinity(lhs) && isInfinity(rhs) && lhs != rhs) {
            return {canonicalNaN, invalidFlag};
        }
        return {isInfinity(lhs) ? lhs : rhs, 0};
    }

    const auto a = unpack(lhs);
    const auto b = unpack(rhs);
    return addMagnitudes({a.significand, a.exponent}, {b.significand, b.exponent},
                         isNegative(lhs), isNegative(rhs), rounding);
}

bool isInvalidProduct(std::uint32_t lhs, std::uint32_t rhs) noexcept {
    return (isInfinity(lhs) && isZero(rhs)) || (isZero(lhs) && isInfinity(rhs));
}

Magnitude exactProduct(std::uint32_t lhs, std::uint32_t rhs) noexcept {
    const auto a = unpack(lhs);
    const auto b = unpack(rhs);
    return {std::uint64_t{a.significand} * b.significand, a.exponent + b.exponent};
}

Result multiply(std::uint32_t lhs, std::uint32_t rhs, Rounding rounding) noexcept {
    if (isInvalidProduct(lhs, rhs)) {
        return {canonicalNaN, invalidFlag};
    }

    const bool negative = isNegative(lhs) != isNegative(rhs);
    if (isInfinity(lhs) || isInfinity(rhs)) {
        return {withSign(exponentMask, negative), 0};
    }
    return roundMagnitude(exactProduct(lhs, rhs), negative, rounding);
}

Result divide(std::uint32_t lhs, std::uint32_t rhs, Rounding rounding) noexcept {
    const bool negative = isNegative(lhs) != isNegative(rhs);
    if ((isInfinity(lhs) && isInfinity(rhs)) || (isZero(lhs) && isZero(rhs))) {
        return {canonicalNaN, invalidFlag};
    }
    if (isInfinity(lhs)) {
        return {withSign(exponentMask, negative), 0};
    }
    if (isInfinity(rhs) || isZero(lhs)) {
        return {withSign(0, negative), 0};
    }
    if (isZero(rhs)) {
        return {withSign(exponentMask, negative), divideByZeroFlag};
    }

    const auto a = normalize(unpack(lhs));
    const auto b = normalize(unpack(rhs));
    const bool shift = a.significand < b.significand;
    const auto numerator = std::uint64_t{a.significand} << (26 + shift);
    const auto quotient = numerator / b.significand;
    const auto extended = quotient | (numerator % b.significand != 0);
    return roundBinary32(negative, a.exponent - b.exponent - shift, extended, rounding);
}

Result squareRoot(std::uint32_t bits, Rounding rounding) noexcept {
    if (isZero(bits)) {
        return {bits, 0};
    }
    if (isNegative(bits)) {
        return {canonicalNaN, invalidFlag};
    }
    if (isInfinity(bits)) {
        return {bits, 0};
    }

    const auto value = normalize(unpack(bits));
    const int exponent = value.exponent + 23;
    const bool odd = exponent % 2 != 0;
    // Scale the radicand so that the integer square root has 27 significant bits.
    const auto radicand = std::uint64_t{value.significand} << (29 + odd);
    std::uint64_t low = std::uint64_t{1} << 26;
    std::uint64_t high = std::uint64_t{1} << 27;
    while (high - low > 1) {
        const auto mid = (low + high) / 2;
        if (mid * mid <= radicand) {
            low = mid;
        } else {
            high = mid;
        }
    }
    return roundBinary32(false, (exponent - odd) / 2, low | (low * low != radicand), rounding);
}

Result toInteger(std::uint32_t bits, bool signedDestination, Rounding rounding) noexcept {
    const bool negative = isNegative(bits);
    const auto positiveLimit = signedDestination ? 0x7fffffffu : 0xffffffffu;
    const auto negativeLimit = signedDestination ? 0x80000000u : 0u;
    const auto saturation = negative ? negativeLimit : positiveLimit;
    if (isNaN(bits)) {
        return {positiveLimit, invalidFlag};
    }
    if (isInfinity(bits)) {
        return {saturation, invalidFlag};
    }

    const auto value = unpack(bits);
    if (value.exponent >= 32) {
        return {saturation, invalidFlag};
    }

    const auto significand = std::uint64_t{value.significand} << 3;
    const auto extended = value.exponent < 0
        ? shiftRightJam(significand, static_cast<unsigned>(-value.exponent))
        : significand << value.exponent;
    const auto magnitude = (extended >> 3) + increment(rounding, negative, extended);
    if (magnitude > saturation) {
        return {saturation, invalidFlag};
    }

    const auto integer = static_cast<std::uint32_t>(magnitude);
    return {negative ? std::uint32_t{0} - integer : integer,
            static_cast<std::uint8_t>((extended & 7) != 0 ? inexactFlag : 0)};
}

}

Result arithmetic(ir::FloatArithmeticOp operation, Rounding rounding, std::uint32_t lhs, std::uint32_t rhs) {
    using O = ir::FloatArithmeticOp;
    const bool binary = operation != O::SQRT;
    if (isNaN(lhs) || (binary && isNaN(rhs))) {
        const bool invalid = isSignalingNaN(lhs) || (binary && isSignalingNaN(rhs));
        return {canonicalNaN, static_cast<std::uint8_t>(invalid ? invalidFlag : 0)};
    }

    switch (operation) {
        case O::ADD:  return add(lhs, rhs, rounding);
        case O::SUB:  return add(lhs, rhs ^ signBit, rounding);
        case O::MUL:  return multiply(lhs, rhs, rounding);
        case O::DIV:  return divide(lhs, rhs, rounding);
        case O::SQRT: return squareRoot(lhs, rounding);
    }
    std::unreachable();
}

Result fused(ir::FloatFusedOp operation, Rounding rounding,
             std::uint32_t lhs, std::uint32_t rhs, std::uint32_t addend) {
    using O = ir::FloatFusedOp;
    if (operation == O::NMSUB || operation == O::NMADD) {
        lhs ^= signBit;
    }
    if (operation == O::MSUB || operation == O::NMADD) {
        addend ^= signBit;
    }

    if (isInvalidProduct(lhs, rhs)) {
        return {canonicalNaN, invalidFlag};
    }
    if (isNaN(lhs) || isNaN(rhs) || isNaN(addend)) {
        const bool invalid = isSignalingNaN(lhs) || isSignalingNaN(rhs) || isSignalingNaN(addend);
        return {canonicalNaN, static_cast<std::uint8_t>(invalid ? invalidFlag : 0)};
    }

    const bool negativeProduct = isNegative(lhs) != isNegative(rhs);
    if (isInfinity(lhs) || isInfinity(rhs)) {
        const auto infinity = withSign(exponentMask, negativeProduct);
        if (isInfinity(addend) && addend != infinity) {
            return {canonicalNaN, invalidFlag};
        }
        return {infinity, 0};
    }
    if (isInfinity(addend)) {
        return {addend, 0};
    }

    const auto c = unpack(addend);
    return addMagnitudes(exactProduct(lhs, rhs), {c.significand, c.exponent},
                         negativeProduct, isNegative(addend), rounding);
}

Result convert(ir::FloatConvertParameters parameters, Rounding rounding, std::uint32_t bits) {
    using T = ir::IRType;
    if (parameters.sourceType == T::F32) {
        return toInteger(bits, parameters.destinationType == T::I32, rounding);
    }

    const bool negative = parameters.sourceType == T::I32 && isNegative(bits);
    const auto magnitude = negative ? std::uint32_t{0} - bits : bits;
    return roundMagnitude({magnitude, 0}, negative, rounding);
}

Result sign(ir::FloatSignOp operation, std::uint32_t magnitude, std::uint32_t source) noexcept {
    using O = ir::FloatSignOp;
    auto sign = source & signBit;
    if (operation == O::NEGATE) {
        sign ^= signBit;
    } else if (operation == O::XOR) {
        sign ^= magnitude & signBit;
    }
    return {(magnitude & ~signBit) | sign, 0};
}

Result minMax(ir::FloatMinMaxOp operation, std::uint32_t lhs, std::uint32_t rhs) noexcept {
    const std::uint8_t flags = isSignalingNaN(lhs) || isSignalingNaN(rhs) ? invalidFlag : 0;
    if (isNaN(lhs)) {
        return {isNaN(rhs) ? canonicalNaN : rhs, flags};
    }
    if (isNaN(rhs)) {
        return {lhs, flags};
    }

    const bool less = orderedKey(lhs) < orderedKey(rhs);
    return {less == (operation == ir::FloatMinMaxOp::MIN) ? lhs : rhs, flags};
}

Result compare(ir::CompareOp condition, bool signaling, std::uint32_t lhs, std::uint32_t rhs) noexcept {
    if (isNaN(lhs) || isNaN(rhs)) {
        const bool invalid = signaling || isSignalingNaN(lhs) || isSignalingNaN(rhs);
        return {0, static_cast<std::uint8_t>(invalid ? invalidFlag : 0)};
    }

    const bool equal = lhs == rhs || ((lhs | rhs) & ~signBit) == 0;
    const bool less = !equal && orderedKey(lhs) < orderedKey(rhs);
    using C = ir::CompareOp;
    switch (condition) {
        case C::EQUAL:     return {equal, 0};
        case C::LESS:      return {less, 0};
        case C::LESSEQUAL: return {less || equal, 0};
        default:           std::unreachable();
    }
}

Result classify(std::uint32_t bits) noexcept {
    const bool negative = (bits & signBit) != 0;
    const auto exponent = bits & exponentMask;
    const auto fraction = bits & fractionMask;
    if (exponent == exponentMask) {
        if (fraction != 0) {
            return {1u << (isSignalingNaN(bits) ? 8 : 9), 0};
        }
        return {1u << (negative ? 0 : 7), 0};
    }
    if (exponent == 0) {
        if (fraction == 0) {
            return {1u << (negative ? 3 : 4), 0};
        }
        return {1u << (negative ? 2 : 5), 0};
    }
    return {1u << (negative ? 1 : 6), 0};
}

}
