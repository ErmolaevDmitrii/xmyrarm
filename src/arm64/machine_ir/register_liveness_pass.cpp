#include "arm64/machine_ir/register_liveness_pass.hpp"

#include <bit>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <utility>

namespace xmyrarm {
namespace arm64 {

namespace {

enum class RegisterAccess {
    ReadOnly,
    WriteFirst,
    ReadWriteFirst
};


[[nodiscard]]
std::optional<RegisterAccess>
getRegisterAccess(
    InstructionOpcode opcode
) noexcept {
    using O = InstructionOpcode;
    using A = RegisterAccess;

    switch (opcode) {
        // Arithmetic instructions.
        case O::ADD:
        case O::SUB:
        case O::MUL:
        case O::SMULL:
        case O::UMULL:
        case O::SDIV:
        case O::UDIV:
        case O::MSUB:

        // Logical instructions.
        case O::AND:
        case O::ORR:
        case O::EOR:
        case O::BIC:
        case O::ORN:
        case O::EON:
        case O::CLZ:
        case O::RBIT:
        case O::REV:

        // Shift instructions.
        case O::LSL:
        case O::LSR:
        case O::ASR:
        case O::RORV:

        // Data movement instructions.
        case O::MOV:
        case O::MOVZ:
        case O::MOVN:

        // Conditional instructions.
        case O::CSET:
        case O::CSEL:

        // Load instructions.
        case O::LDR:
        case O::LDRB:
        case O::LDRH:
        case O::LDRSB:
        case O::LDRSH:
            return A::WriteFirst;

        // MOVK preserves part of its destination.
        case O::MOVK:
            return A::ReadWriteFirst;

        // Comparison instructions.
        case O::CMP:
        case O::CMN:

        // Store instructions.
        case O::STR:
        case O::STRB:
        case O::STRH:

        // Branch instructions.
        case O::B:
        case O::B_COND:
        case O::BR:
        case O::RET:

        // System instructions.
        case O::NOP:
        case O::DMB:
            return A::ReadOnly;

        default:
            return std::nullopt;
    }
}

template<typename Visitor>
[[nodiscard]]
bool visitRegisters(
    const Operand& operand,
    Visitor&& visitor
) {
    if (const auto* reg =
            std::get_if<RegisterOperand>(&operand)) {
        return visitor(*reg);
    }

    if (const auto* shifted =
            std::get_if<ShiftedRegisterOperand>(
                &operand
            )) {
        return visitor(shifted->reg);
    }

    if (const auto* extended =
            std::get_if<ExtendedRegisterOperand>(
                &operand
            )) {
        return visitor(extended->reg);
    }

    if (const auto* memory =
            std::get_if<MemoryOperand>(&operand)) {

        if (!visitor(memory->base)) {
            return false;
        }

        if (const auto* shifted =
                std::get_if<ShiftedRegisterOperand>(
                    &memory->offset
                )) {
            return visitor(shifted->reg);
        }

        if (const auto* extended =
                std::get_if<ExtendedRegisterOperand>(
                    &memory->offset
                )) {
            return visitor(extended->reg);
        }
    }

    return true;
}

}

PassResult
ARM64RegisterLivenessPass::run(
    ARM64MachineIRBlock& block
) {
    using A = RegisterAccess;
    using L = OperandLayout;
    using E = PassErrorCode;
    using O = InstructionOpcode;

    intervals_.clear();
    reservedPhysicalRegisters_.reset();

    RegisterLiveIntervals intervals;
    ReservedPhysicalRegisters reservedPhysicalRegisters;

    using RegisterIds = std::unordered_set<std::uint32_t>;
    RegisterIds definedRegisters;
    std::unordered_map<std::size_t, RegisterIds> branchDefinitions;
    bool reachesNext = true;

    std::unordered_map<
        std::uint32_t,
        std::size_t
    > intervalIndices;

    const auto instructions =
        std::as_const(block).getInstructions();

    for (std::size_t index = 0;
         index < instructions.size();
         ++index) {

        const auto& instruction =
            instructions[index];

        const auto operands =
            instruction.getOperands();

        if (!instruction.validateInstruction()) {
            return std::unexpected(
                PassError{
                    E::InvalidInstruction,
                    index
                }
            );
        }

        switch (instruction.getLayout()) {
            case L::GUEST_TARGET:
            case L::COND_GUEST_TARGET:
                return std::unexpected(
                    PassError{
                        E::UnresolvedBranchTarget,
                        index
                    }
                );

            case L::REG_GUEST_MEM:
            case L::REG_GUEST_REG:
            case L::GUEST_SYSCALL:
                return std::unexpected(
                    PassError{
                        E::UnresolvedGuestOperand,
                        index
                    }
                );

            default:
                break;
        }

        const auto opcode = instruction.getOpcode();
        if (opcode == O::BL || opcode == O::BLR) {
            return std::unexpected(PassError{E::UnsupportedControlFlow, index});
        }

        const auto incoming = branchDefinitions.find(index);
        if (incoming != branchDefinitions.end()) {
            if (reachesNext) {
                std::erase_if(definedRegisters, [&](std::uint32_t id) {
                    return !incoming->second.contains(id);
                });
            } else {
                definedRegisters = std::move(incoming->second);
            }
            branchDefinitions.erase(incoming);
        } else if (!reachesNext) {
            return std::unexpected(PassError{E::InvalidBlock, index});
        }

        std::optional<std::size_t> branchTarget;
        if (opcode == O::B || opcode == O::B_COND) {
            const auto& target = std::get<ImmediateOperand>(operands.back());
            const auto displacement = std::bit_cast<std::int64_t>(target.value) / 4;
            if (displacement <= 0 ||
                static_cast<std::uint64_t>(displacement) >= instructions.size() - index) {
                return std::unexpected(PassError{E::UnsupportedControlFlow, index});
            }
            branchTarget = index + static_cast<std::size_t>(displacement);
        }

        if (opcode == O::RET && operands.empty()) {
            reservedPhysicalRegisters.set(30);
        }

        const auto access =
            getRegisterAccess(
                opcode
            );

        if (!access) {
            return std::unexpected(
                PassError{
                    E::InvalidInstruction,
                    index
                }
            );
        }

        const auto reservePhysicalRegister = [&](const RegisterOperand& operand) {
            if (operand.isPhysicalRegister() && operand.getRegisterType() == RegisterType::GPR) {
                reservedPhysicalRegisters.set(operand.getRegisterID());
            }
        };

        const auto readRegister =
            [&](const RegisterOperand& operand)
                -> bool {

            const auto* reg =
                std::get_if<VirtualRegister>(
                    &operand.reg
                );

            if (!reg) {
                reservePhysicalRegister(operand);
                return true;
            }

            if (!definedRegisters.contains(reg->id)) {
                return false;
            }

            intervals[intervalIndices.at(reg->id)].end = index;

            return true;
        };

        const auto writeRegister =
            [&](const RegisterOperand& operand) {

            const auto* reg =
                std::get_if<VirtualRegister>(
                    &operand.reg
                );

            if (!reg) {
                reservePhysicalRegister(operand);
                return;
            }

            definedRegisters.insert(reg->id);

            const auto [it, inserted] =
                intervalIndices.try_emplace(
                    reg->id,
                    intervals.size()
                );

            if (inserted) {
                intervals.push_back(
                    RegisterLiveInterval {
                        .virtualRegisterId = reg->id,
                        .start = index,
                        .end   = index
                    }
                );
            }
            else {
                intervals[it->second].end = index;
            }
        };

        for (std::size_t operandIndex = 0;
             operandIndex < operands.size();
             ++operandIndex) {

            if (operandIndex == 0 &&
                *access == A::WriteFirst) {
                continue;
            }

            if (!visitRegisters(
                    operands[operandIndex],
                    readRegister
                )) {
                return std::unexpected(
                    PassError{
                        E::UnresolvedVirtualRegister,
                        index
                    }
                );
            }
        }

        if (*access != A::ReadOnly) {

            if (operands.empty()) {
                return std::unexpected(
                    PassError{
                        E::InvalidInstruction,
                        index
                    }
                );
            }

            const auto* destination =
                std::get_if<RegisterOperand>(
                    &operands[0]
                );

            if (!destination) {
                return std::unexpected(
                    PassError{
                        E::InvalidInstruction,
                        index
                    }
                );
            }

            writeRegister(*destination);
        }

        if (branchTarget) {
            const auto [target, inserted] =
                branchDefinitions.try_emplace(*branchTarget, definedRegisters);
            if (!inserted) {
                std::erase_if(target->second, [&](std::uint32_t id) {
                    return !definedRegisters.contains(id);
                });
            }
        }
        reachesNext = opcode != O::B && opcode != O::BR && opcode != O::RET;
    }

    if (block.getGuestFallthroughPC()) {
        return std::unexpected(
            PassError{
                E::UnresolvedBranchTarget,
                std::nullopt
            }
        );
    }

    intervals_ = std::move(intervals);
    reservedPhysicalRegisters_ = reservedPhysicalRegisters;

    return {};
}

}
}
