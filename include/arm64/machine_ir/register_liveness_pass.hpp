#ifndef ARM64_MACHINE_IR_REGISTER_LIVENESS_PASS_HPP
#define ARM64_MACHINE_IR_REGISTER_LIVENESS_PASS_HPP

#include <cstdint>
#include <cstddef>
#include <vector>
#include <bitset>

#include "machine_ir_pass.hpp"

namespace xmyrarm {
namespace arm64 {

struct RegisterLiveInterval {
    std::uint32_t virtualRegisterId;

    std::size_t start;
    std::size_t end;

    [[nodiscard]]
    bool intersects(
        const RegisterLiveInterval& other
    ) const noexcept {
        return start <= other.end &&
               other.start <= end;
    }
};

using RegisterLiveIntervals =
    std::vector<RegisterLiveInterval>;

using ReservedPhysicalRegisters = std::bitset<31>;

class ARM64RegisterLivenessPass final
    : public ARM64MachineIRPass {
public:
    explicit ARM64RegisterLivenessPass(
        RegisterLiveIntervals& intervals
    ) noexcept : intervals_(intervals) {}

    std::string_view name() const noexcept override {
        return "register liveness";
    }

    PassResult run(
        ARM64MachineIRBlock& block
    ) override;

    [[nodiscard]]
    const RegisterLiveIntervals&
    getIntervals() const noexcept {
        return intervals_;
    }

    [[nodiscard]]
    const ReservedPhysicalRegisters&
    getReservedPhysicalRegisters() const noexcept {
        return reservedPhysicalRegisters_;
    }

private:
    RegisterLiveIntervals& intervals_;
    ReservedPhysicalRegisters reservedPhysicalRegisters_;
};

}
}

#endif
