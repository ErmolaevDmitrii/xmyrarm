#ifndef ARM64_MACHINE_IR_MACHINE_IR_BLOCK_HPP
#define ARM64_MACHINE_IR_MACHINE_IR_BLOCK_HPP

#include <vector>
#include <optional>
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

    void replaceInstructions(Instructions instructions) {
        instructions_.swap(instructions);
    }

    [[nodiscard]]
    std::optional<std::uint64_t> getGuestFallthroughPC() const noexcept {
        return guestFallthroughPC_;
    }

    void setGuestFallthroughPC(std::uint64_t pc) noexcept {
        guestFallthroughPC_ = pc;
    }

    void clearGuestFallthroughPC() noexcept {
        guestFallthroughPC_.reset();
    }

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
        clearGuestFallthroughPC();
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
    std::optional<std::uint64_t> guestFallthroughPC_;
};

}
}

#endif