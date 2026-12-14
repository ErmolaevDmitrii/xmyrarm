#ifndef ARM64_MACHINE_IR_MACHINE_IR_BLOCK_HPP
#define ARM64_MACHINE_IR_MACHINE_IR_BLOCK_HPP

#include <vector>
#include <span>

#include "../../machine_ir/machine_ir_block.hpp"
#include "../instruction.hpp"

namespace xmyrarm {
namespace arm64 {

class ARM64MachineIRBlock final : public xmyrarm::MachineIRBlock {
public:
    using Instruction    = ARM64Instruction;
    using Instructions   = std::vector<Instruction>;

private:
    Instructions instructions_;

public:
    ARM64MachineIRBlock(): nextVirtualRegisterId_(0) {}

    void append(Instruction instruction) {
        instructions_.push_back(std::move(instruction));
    }

    [[nodiscard]]
    std::span<const Instruction>
    getInstructions(void) const & noexcept {
        return instructions_;
    }

    [[nodiscard]]
    std::span<Instruction>
    getInstructions(void) & noexcept  {
        return instructions_;
    }

    std::span<Instruction> getInstructions() && = delete;
    std::span<const Instruction> getInstructions() const && = delete;

    [[nodiscard]]
    std::size_t size(void) const noexcept override {
        return instructions_.size();
    }

    void clear() noexcept override {
        instructions_.clear();
    }

    [[nodiscard]]
    RegisterOperand createVirtualRegister(
        RegisterWidth width
    ) {
        return RegisterOperand {
            .reg = VirtualRegister{
                .id = nextVirtualRegisterId_++
            },
            .width = width
        };
    }

private:
    std::uint32_t nextVirtualRegisterId_;
};

}
}

#endif