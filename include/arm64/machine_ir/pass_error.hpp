#ifndef ARM64_MACHINE_IR_PASS_ERROR_HPP
#define ARM64_MACHINE_IR_PASS_ERROR_HPP

#include <cstddef>
#include <optional>
#include <string>

namespace xmyrarm::arm64 {

enum class PassErrorCode {
    InvalidInstruction,
    InvalidOperand,

    RegisterPressureExceeded,
    RegisterAllocationFailed,

    UnresolvedVirtualRegister,
    UnresolvedBranchTarget,
    UnresolvedGuestOperand,

    InvalidBlock,
    UnsupportedControlFlow
};

struct PassError {
    PassErrorCode code;

    std::optional<std::size_t> instructionIndex;
    std::string passName{};
};

}

#endif
