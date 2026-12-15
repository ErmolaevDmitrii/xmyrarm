#ifndef ARM64_MACHINE_IR_MACHINE_IR_PASS_HPP
#define ARM64_MACHINE_IR_MACHINE_IR_PASS_HPP

#include <expected>
#include <string_view>

#include "machine_ir_block.hpp"
#include "pass_error.hpp"

namespace xmyrarm {
namespace arm64 {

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
