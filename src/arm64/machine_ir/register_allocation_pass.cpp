#include "arm64/machine_ir/register_allocation_pass.hpp"
#include "arm64/machine_ir/register_liveness_pass.hpp"

#include <algorithm>
#include <optional>
#include <unordered_map>
#include <vector>
#include <utility>

namespace xmyrarm {
namespace arm64 {

namespace {

constexpr std::uint8_t FirstAllocatableRegister = 1;
constexpr std::uint8_t LastAllocatableRegister  = 15;

struct ActiveRegister {
    std::size_t  end;
    std::uint8_t physicalRegisterId;
};

}

PassResult
ARM64RegisterAllocationPass::run(
    ARM64MachineIRBlock& block
) {
    using E = PassErrorCode;

    RegisterLiveIntervals intervals;
    ARM64RegisterLivenessPass liveness(intervals);
    if (auto result = liveness.run(block); !result) {
        return result;
    }

    std::ranges::sort(
        intervals,
        {},
        &RegisterLiveInterval::start
    );

    std::unordered_map<std::uint32_t, std::uint8_t> allocations;

    std::vector<ActiveRegister> active;

    allocations.reserve(intervals.size());
    active.reserve(15);

    ReservedPhysicalRegisters available;

    for (std::uint8_t id = FirstAllocatableRegister;
         id <= LastAllocatableRegister;
         ++id) {

        available.set(id);
    }

    available &=
        ~liveness.getReservedPhysicalRegisters();

    for (const auto& interval : intervals) {

        if (interval.start > interval.end ||
            interval.end >= block.size()) {

            return std::unexpected(
                PassError {
                    E::InvalidBlock,
                    std::nullopt
                }
            );
        }

        std::erase_if(
            active,
            [&](const ActiveRegister& reg) {

                if (reg.end < interval.start) {
                    available.set(
                        reg.physicalRegisterId
                    );

                    return true;
                }

                return false;
            }
        );

        std::optional<std::uint8_t> physicalId;

        for (std::uint8_t id = FirstAllocatableRegister;
             id <= LastAllocatableRegister;
             ++id) {

            if (available.test(id)) {
                physicalId = id;
                break;
            }
        }

        if (!physicalId) {
            return std::unexpected(
                PassError {
                    E::RegisterPressureExceeded,
                    interval.start
                }
            );
        }

        available.reset(*physicalId);

        const auto [it, inserted] =
            allocations.emplace(
                interval.virtualRegisterId,
                *physicalId
            );

        if (!inserted) {
            return std::unexpected(
                PassError {
                    E::InvalidBlock,
                    interval.start
                }
            );
        }

        active.push_back(
            ActiveRegister {
                .end = interval.end,
                .physicalRegisterId = *physicalId
            }
        );
    }

    const auto originalInstructions =
        std::as_const(block).getInstructions();

    ARM64MachineIRBlock::Instructions instructions;
    instructions.reserve(originalInstructions.size());

    const auto lookup = [&](VirtualRegister reg) -> std::optional<PhysicalRegister> {
        const auto it = allocations.find(reg.id);
        if (it == allocations.end()) {
            return std::nullopt;
        }
        return PhysicalRegister{it->second, RegisterType::GPR};
    };

    for (std::size_t index = 0;
         index < originalInstructions.size();
         ++index) {
        auto instruction = originalInstructions[index].withAllocatedRegisters(lookup);
        if (!instruction) {
            return std::unexpected(
                PassError{
                    E::UnresolvedVirtualRegister,
                    index
                }
            );
        }
        if (!instruction->validateInstruction()) {
            return std::unexpected(
                PassError{
                    E::InvalidInstruction,
                    index
                }
            );
        }
        instructions.push_back(std::move(*instruction));
    }

    block.replaceInstructions(std::move(instructions));
    return {};
}

}
}
