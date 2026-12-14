#ifndef ARM64_MACHINE_IR_MACHINE_IR_PASS_MANAGER_HPP
#define ARM64_MACHINE_IR_MACHINE_IR_PASS_MANAGER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include <utility>

#include "machine_ir_block.hpp"
#include "machine_ir_pass.hpp"
#include "arm64/machine_ir/memory_lowering_pass.hpp"
#include "arm64/machine_ir/block_exit_lowering_pass.hpp"
#include "arm64/machine_ir/register_liveness_pass.hpp"
#include "arm64/machine_ir/register_allocation_pass.hpp"
#include "arm64/machine_ir/verify_encodable_pass.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64MachineIRPassManager {
public:
    ARM64MachineIRPassManager() = default;

    ARM64MachineIRPassManager(
        std::size_t registersOffset,
        std::size_t pcOffset
    );

    bool addPass(
        std::unique_ptr<ARM64MachineIRPass> pass
    );

    [[nodiscard]]
    PassResult run(
        ARM64MachineIRBlock& block
    );

private:
    std::vector<
        std::unique_ptr<ARM64MachineIRPass>
    > passes_;
};

}
}

#endif