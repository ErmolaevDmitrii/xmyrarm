#ifndef ARM64_MACHINE_IR_REGISTER_ALLOCATION_PASS_HPP
#define ARM64_MACHINE_IR_REGISTER_ALLOCATION_PASS_HPP

#include "machine_ir_pass.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64RegisterAllocationPass final
    : public ARM64MachineIRPass {

public:
    std::string_view name() const noexcept override {
        return "register allocation";
    }

    PassResult run(
        ARM64MachineIRBlock& block
    ) override;
};

}
}

#endif
