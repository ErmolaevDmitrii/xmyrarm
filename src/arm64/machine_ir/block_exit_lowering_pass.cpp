#include "arm64/machine_ir/block_exit_lowering_pass.hpp"

namespace xmyrarm {
namespace arm64 {
namespace {

using O = InstructionOpcode;
using L = OperandLayout;
using E = PassErrorCode;
using Instructions = ARM64MachineIRBlock::Instructions;
using BlockExitReason = xmyrarm::runtime::BlockExitReason;

RegisterOperand physicalRegister(std::uint8_t id, RegisterWidth width) {
    PhysicalRegister reg{};
    reg.id = id;
    reg.type = RegisterType::GPR;
    return RegisterOperand{.reg = reg, .width = width};
}

bool fitsGuestPC(std::uint64_t pc) noexcept {
    return pc <= std::numeric_limits<std::uint32_t>::max();
}

RegisterOperand materializePC(ARM64MachineIRBlock& block,
                              Instructions& out,
                              std::uint32_t pc) {
    const auto reg = block.createVirtualRegister(RegisterWidth::W);
    out.push_back({O::MOVZ, {reg, ImmediateOperand{.value = pc & 0xFFFFu}}});
    if ((pc >> 16) != 0) {
        out.push_back({O::MOVK, {reg, ImmediateOperand{.value = pc >> 16},
                                    ImmediateOperand{.value = 16}}});
    }
    return reg;
}

void emitExit(Instructions& out, const RegisterOperand& pc,
              BlockExitReason reason, std::size_t pcOffset) {
    const auto state  = physicalRegister(0, RegisterWidth::X);
    const auto result = physicalRegister(0, RegisterWidth::W);

    MemoryOperand pcSlot{};
    pcSlot.base = state;
    ImmediateMemoryOffsetOperand offset{};
    offset.mode = AddressingMode::Offset;
    offset.value = static_cast<std::int64_t>(pcOffset);
    pcSlot.offset = offset;

    out.push_back({O::STR, {pc, pcSlot}});
    out.push_back({O::MOVZ, {result, ImmediateOperand{
        .value = static_cast<std::uint32_t>(reason)}}});
    out.push_back({O::RET, {}});
}

void emitConstantExit(ARM64MachineIRBlock& block, Instructions& out,
                      std::uint32_t pc, BlockExitReason reason,
                      std::size_t pcOffset) {
    const auto reg = materializePC(block, out, pc);
    emitExit(out, reg, reason, pcOffset);
}

std::optional<std::uint32_t> immediatePC(const Operand& operand) {
    const auto* target = std::get_if<GuestBranchTargetOperand>(&operand);
    if (!target) return std::nullopt;
    const auto* imm = std::get_if<GuestBranchTargetOperand::ImmediateTarget>(
        &target->target);
    if (!imm) return std::nullopt;

    const auto& [value, width] = *imm;
    if (width != RegisterWidth::W || !fitsGuestPC(value)) return std::nullopt;
    return static_cast<std::uint32_t>(value);
}

PassResult invalid(std::size_t index) {
    return std::unexpected(PassError{E::InvalidInstruction, index});
}

PassResult invalidBlock(std::optional<std::size_t> index = std::nullopt) {
    return std::unexpected(PassError{E::InvalidBlock, index});
}

}

PassResult ARM64BlockExitLoweringPass::run(ARM64MachineIRBlock& block) {
    if (pcOffset_ % 4 != 0 || pcOffset_ / 4 > 4095) {
        return invalidBlock();
    }

    const auto input = std::as_const(block).getInstructions();
    const auto fallthroughPC = block.getGuestFallthroughPC();
    Instructions out;
    out.reserve(input.size() + 10);
    bool terminated = false;

    for (std::size_t i = 0; i < input.size(); ++i) {
        const auto& inst    = input[i];
        const auto operands = inst.getOperands();
        const auto opcode   = inst.getOpcode();

        switch (inst.getLayout()) {
            case L::COND_GUEST_TARGET: {
                if (opcode != O::B_COND || operands.size() != 2 ||
                    i == 0 || input[i - 1].getOpcode() != O::CMP ||
                    input.size() - i != 2) {
                    return invalid(i);
                }
                const auto& next         = input[i + 1];
                const auto  nextOperands = next.getOperands();

                if (next.getOpcode() != O::B ||
                    next.getLayout() != L::GUEST_TARGET ||
                    nextOperands.size() != 1) {
                    return invalid(i + 1);
                }

                const auto* condition = std::get_if<ConditionOperand>(&operands[0]);
                const auto  taken     = immediatePC(operands[1]);
                const auto  notTaken  = immediatePC(nextOperands[0]);

                if (!condition || static_cast<unsigned>(condition->code) >= 14 ||
                    !taken || !notTaken) {
                    return invalid(i);
                }
                if (fallthroughPC && *fallthroughPC != *notTaken) {
                    return invalidBlock(i);
                }

                Instructions falseExit;
                emitConstantExit(block, falseExit, *notTaken,
                                 BlockExitReason::Continue, pcOffset_);

                const auto displacement = 4u * (1u + falseExit.size());
                out.push_back({O::B_COND, {*condition, ImmediateOperand{
                    .value = static_cast<std::uint64_t>(displacement)}}});
                for (auto& lowered : falseExit) out.push_back(std::move(lowered));
                emitConstantExit(block, out, *taken,
                                 BlockExitReason::Continue, pcOffset_);
                ++i;
                terminated = true;
                break;
            }

            case L::GUEST_TARGET: {
                if (i + 1 != input.size() || fallthroughPC || operands.size() != 1) {
                    return invalidBlock(i);
                }
                const auto* target = std::get_if<GuestBranchTargetOperand>(&operands[0]);
                if (!target) return invalid(i);

                if (opcode == O::B) {
                    const auto pc = immediatePC(operands[0]);
                    if (!pc) return invalid(i);
                    emitConstantExit(block, out, *pc,
                                     BlockExitReason::Continue, pcOffset_);
                } else if (opcode == O::BR) {
                    const auto* reg = std::get_if<RegisterOperand>(&target->target);
                    if (!reg || reg->width != RegisterWidth::W) return invalid(i);
                    emitExit(out, *reg, BlockExitReason::Continue, pcOffset_);
                } else {
                    return invalid(i);
                }
                terminated = true;
                break;
            }

            case L::GUEST_SYSCALL: {
                if (opcode != O::RET || operands.size() != 1 ||
                    i + 1 != input.size() || fallthroughPC) {
                    return invalidBlock(i);
                }
                const auto* syscall = std::get_if<GuestSyscallOperand>(&operands[0]);
                if (!syscall) return invalid(i);

                const auto& [instructionPC, resumePC, width] = *syscall;
                if (width != RegisterWidth::W || !fitsGuestPC(instructionPC) ||
                    !fitsGuestPC(resumePC) ||
                    static_cast<std::uint32_t>(resumePC) !=
                        static_cast<std::uint32_t>(instructionPC) + std::uint32_t{4}) {
                    return invalid(i);
                }
                emitConstantExit(block, out, static_cast<std::uint32_t>(instructionPC),
                                 BlockExitReason::Syscall, pcOffset_);
                terminated = true;
                break;
            }

            default:
                if (opcode == O::B || opcode == O::B_COND || opcode == O::BR ||
                    opcode == O::BL || opcode == O::BLR || opcode == O::RET) {
                    return invalid(i);
                }
                out.push_back(inst);
                break;
        }
    }

    if (!terminated) {
        if (!fallthroughPC || !fitsGuestPC(*fallthroughPC)) return invalidBlock();
        emitConstantExit(block, out, static_cast<std::uint32_t>(*fallthroughPC),
                         BlockExitReason::Continue, pcOffset_);
    }

    block.replaceInstructions(std::move(out));
    block.clearGuestFallthroughPC();
    return {};
}

}
}
