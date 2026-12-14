#ifndef ARM64_MACHINE_IR_MACHINE_IR_PASS_HPP
#define ARM64_MACHINE_IR_MACHINE_IR_PASS_HPP

#include <optional>
#include <expected>
#include <cstddef>
#include <string>
#include <string_view>

#include "machine_ir_block.hpp"

namespace xmyrarm {
namespace arm64 {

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

using PassResult = std::expected<void, PassError>;

class ARM64MachineIRPass {
public:
    virtual ~ARM64MachineIRPass() = default;

    [[nodiscard]]
    virtual std::string_view name() const noexcept = 0;

    [[nodiscard]]
    virtual PassResult run(
        ARM64MachineIRBlock& block
    ) = 0;
};

}
}

#endif
