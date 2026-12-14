#include "arm64/machine_ir/machine_ir_pass_manager.hpp"

namespace xmyrarm {
namespace arm64 {

ARM64MachineIRPassManager::ARM64MachineIRPassManager(
    std::size_t registersOffset,
    std::size_t pcOffset
) {
    addPass(
        std::make_unique<ARM64MemoryLoweringPass>(
            registersOffset
        )
    );

    addPass(
        std::make_unique<ARM64BlockExitLoweringPass>(
            pcOffset
        )
    );

    auto livenessPass =
        std::make_unique<ARM64RegisterLivenessPass>();

    auto allocationPass =
        std::make_unique<ARM64RegisterAllocationPass>(
            *livenessPass
        );

    addPass(std::move(livenessPass));
    addPass(std::move(allocationPass));

    addPass(
        std::make_unique<ARM64VerifyEncodablePass>()
    );
}

bool
ARM64MachineIRPassManager::addPass(
    std::unique_ptr<ARM64MachineIRPass> pass
) {
    if (!pass) {
        return false;
    }

    passes_.push_back(std::move(pass));

    return true;
}

PassResult
ARM64MachineIRPassManager::run(
    ARM64MachineIRBlock& block
) {
    for (const auto& pass : passes_) {
        auto result = pass->run(block);

        if (!result) {
            result.error().passName = pass->name();
            return result;
        }
    }

    return {};
}

}
}
