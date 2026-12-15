#ifndef ARM64_MACHINE_IR_MEMORY_LOWERING_PASS_HPP
#define ARM64_MACHINE_IR_MEMORY_LOWERING_PASS_HPP

#include <cstddef>

#include "machine_ir_pass.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64MemoryLoweringPass final
    : public ARM64MachineIRPass {

public:
    explicit ARM64MemoryLoweringPass(
        std::size_t registersOffset
    ) noexcept
        : registersOffset_(registersOffset) {}

    std::string_view name() const noexcept override {
        return "memory lowering";
    }

    PassResult run(
        ARM64MachineIRBlock& block
    ) override;

private:
    std::size_t registersOffset_;
};

}
}

#endif