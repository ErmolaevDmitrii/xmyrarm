#include "interpreter/ir_interpreter.hpp"

namespace xmyrarm {
namespace interpreter {

namespace {

enum class HelperErrorCode : std::uint8_t {
    InvalidIRType,
    InvalidGuestRegister,
    GuestRegisterReadFailed,
    GuestRegisterWriteFailed,
    InvalidMemoryAccessSize
};

using HelperError = std::variant<
    IRExecutionContextError,
    runtime::GuestMemoryError,
    HelperErrorCode
>;

using OperandResult = std::expected<
    std::uint64_t,
    HelperError
>;

using OperationResult = std::expected<
    void,
    HelperError
>;

[[nodiscard]]
unsigned getTypeBitWidth(IRType type) noexcept {
    switch (type) {
        case IRType::I8:
        case IRType::U8:
            return 8;

        case IRType::I16:
        case IRType::U16:
            return 16;

        case IRType::I32:
        case IRType::U32:
            return 32;

        case IRType::I64:
        case IRType::U64:
            return 64;
    }

    return 0;
}

[[nodiscard]]
std::uint64_t getTypeMask(IRType type) noexcept {
    const unsigned bits = getTypeBitWidth(type);

    if (bits == 0) {
        return 0;
    }

    if (bits == 64) {
        return UINT64_MAX;
    }

    return (UINT64_C(1) << bits) - 1;
}

[[nodiscard]]
std::uint64_t truncateToType(
    std::uint64_t value,
    IRType        type
) noexcept {
    return value & getTypeMask(type);
}

[[nodiscard]]
std::int64_t interpretSigned(
    std::uint64_t value,
    IRType        type
) noexcept {
    const unsigned bits = getTypeBitWidth(type);

    if (bits == 0) {
        return 0;
    }

    value = truncateToType(value, type);

    const std::uint64_t signBit =
        UINT64_C(1) << (bits - 1);

    if ((value & signBit) == 0) {
        return static_cast<std::int64_t>(value);
    }

    return -1 - static_cast<std::int64_t>(
        (~value) & getTypeMask(type)
    );
}

[[nodiscard]]
OperandResult resolveOperand(
    const IROperand&          operand,
    const IRExecutionContext& context
) {
    return std::visit(
        [&context](const auto& source) -> OperandResult {
            using T = std::decay_t<decltype(source)>;

            if constexpr (std::is_same_v<T, IRValue>) {
                auto result = context.getValue(source);

                if (!result) {
                    return std::unexpected(
                        HelperError{result.error()}
                    );
                }

                return *result;
            }
            else if constexpr (
                std::is_same_v<T, IRImmediate>
            ) {
                return truncateToType(
                    source.value,
                    source.type
                );
            }
        },
        operand
    );
}


[[nodiscard]]
OperationResult defineDestination(
    const IRValue&      destination,
    std::uint64_t       value,
    IRExecutionContext& context
) {
    auto result = context.defineValue(
        destination,
        truncateToType(value, destination.type)
    );

    if (!result) {
        return std::unexpected(
            HelperError{result.error()}
        );
    }

    return {};
}

[[nodiscard]]
OperandResult readGuestRegister(
    const IRGuestRegister&    reg,
    const IRExecutionContext& context
) {
    const auto& cpu = context.cpuState();

    const auto info = cpu.getRegisterInfo(reg.id);

    if (!info.has_value()) {
        return std::unexpected(
            HelperError{
                HelperErrorCode::InvalidGuestRegister
            }
        );
    }

    if (info->bitWidth != getTypeBitWidth(reg.type)) {
        return std::unexpected(
            HelperError{
                HelperErrorCode::InvalidIRType
            }
        );
    }

    if (info->readsAsZero) {
        return std::uint64_t{0};
    }

    const auto value = cpu.readRegister(reg.id);

    if (!value.has_value()) {
        return std::unexpected(
            HelperError{
                HelperErrorCode::GuestRegisterReadFailed
            }
        );
    }

    return truncateToType(*value, reg.type);
}

[[nodiscard]]
OperationResult writeGuestRegister(
    const IRGuestRegister& reg,
    std::uint64_t          value,
    IRExecutionContext&    context
) {
    auto& cpu = context.cpuState();

    const auto info = cpu.getRegisterInfo(reg.id);

    if (!info.has_value()) {
        return std::unexpected(
            HelperError{
                HelperErrorCode::InvalidGuestRegister
            }
        );
    }

    if (info->bitWidth != getTypeBitWidth(reg.type)) {
        return std::unexpected(
            HelperError{
                HelperErrorCode::InvalidIRType
            }
        );
    }

    if (info->readsAsZero) {
        return {};
    }

    const auto result = cpu.writeRegister(
        reg.id,
        truncateToType(value, reg.type)
    );

    if (result != CPUState::WriteRegisterResult::OK) {
        return std::unexpected(
            HelperError{
                HelperErrorCode::GuestRegisterWriteFailed
            }
        );
    }

    return {};
}

[[nodiscard]]
OperandResult readMemory(
    std::uint64_t             address,
    std::size_t               size,
    const IRExecutionContext& context
) {
    if (size == 0 || size > sizeof(std::uint64_t)) {
        return std::unexpected(
            HelperError{
                HelperErrorCode::InvalidMemoryAccessSize
            }
        );
    }

    auto result = context.memory().read(address, size);

    if (!result) {
        return std::unexpected(
            HelperError{result.error()}
        );
    }

    std::uint64_t value = 0;

    for (std::size_t i = 0; i < size; ++i) {
        value |=
            static_cast<std::uint64_t>((*result)[i])
            << (i * 8);
    }

    return value;
}

[[nodiscard]]
OperationResult writeMemory(
    std::uint64_t       address,
    std::uint64_t       value,
    std::size_t         size,
    IRExecutionContext& context
) {
    if (size == 0 || size > sizeof(std::uint64_t)) {
        return std::unexpected(
            HelperError{
                HelperErrorCode::InvalidMemoryAccessSize
            }
        );
    }

    auto result = context.memory().write(address, size);

    if (!result) {
        return std::unexpected(
            HelperError{result.error()}
        );
    }

    for (std::size_t i = 0; i < size; ++i) {
        (*result)[i] = static_cast<std::uint8_t>(
            value >> (i * 8)
        );
    }

    return {};
}

}

}
}