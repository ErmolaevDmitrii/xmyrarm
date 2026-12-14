#ifndef ARM64_MACHINE_IR_MACHINE_IR_PASS_MANAGER_HPP
#define ARM64_MACHINE_IR_MACHINE_IR_PASS_MANAGER_HPP

#include <memory>
#include <vector>

#include "machine_ir_block.hpp"
#include "machine_ir_pass.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64MachineIRPassManager {
public:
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