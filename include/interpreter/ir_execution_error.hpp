
#ifndef INTERPRETER_IR_EXECUTION_ERROR_HPP
#define INTERPRETER_IR_EXECUTION_ERROR_HPP

#include <cstdint>
#include <optional>

#include "ir_execution_context.hpp"

namespace xmyrarm {
namespace interpreter {

enum class IRExecutionErrorCode : std::uint8_t {
    UnsupportedInstruction,
    InvalidInstruction,

    InvalidOperand,
    InvalidOperandType,
    InvalidDestination,

    UndefinedSSAValue,
    DuplicateSSAValue,
    SSAValueTypeMismatch,

    InvalidGuestRegister,
    GuestRegisterReadFailed,
    GuestRegisterWriteFailed,

    GuestCsrAccessFailed,

    GuestMemoryAccessFailed,

    InvalidControlFlow,
    UnsupportedOperation,
    InstructionAddressMisaligned
};

struct IRExecutionError {
    IRExecutionErrorCode code;

    std::optional<IRExecutionContextError>
        contextError = std::nullopt;

    std::optional<runtime::GuestMemoryError>
        memoryError = std::nullopt;
};

}
}

#endif
