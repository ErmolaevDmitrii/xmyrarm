#ifndef ARM64_MACHINE_IR_BLOCK_EXIT_LOWERING_PASS_HPP
#define ARM64_MACHINE_IR_BLOCK_EXIT_LOWERING_PASS_HPP

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <variant>

#include "machine_ir_pass.hpp"
#include "../../runtime/block_exit_reason.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64BlockExitLoweringPass final
    : public ARM64MachineIRPass {
public:
    explicit ARM64BlockExitLoweringPass(
        std::size_t pcOffset
    ) noexcept : pcOffset_(pcOffset) {}

    std::string_view name() const noexcept override {
        return "block exit lowering";
    }

    PassResult run(
        ARM64MachineIRBlock& block
    ) override;

private:
    std::size_t pcOffset_;
};

}
}

#endif