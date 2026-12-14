#include "arm64/machine_ir/memory_lowering_pass.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <variant>

namespace xmyrarm {
namespace arm64 {

namespace {

using O = InstructionOpcode;
using L = OperandLayout;
using E = PassErrorCode;

constexpr std::uint8_t CPU_STATE_REG    = 0;
constexpr std::uint8_t GUEST_MEMORY_REG = 1;

constexpr std::size_t GUEST_REGISTER_SIZE  = 4;
constexpr std::size_t GUEST_REGISTER_COUNT = 32;

[[nodiscard]]
RegisterOperand physicalRegister(
    std::uint8_t  id,
    RegisterWidth width
) {
    PhysicalRegister reg{};

    reg.id   = id;
    reg.type = RegisterType::GPR;

    return RegisterOperand {
        .reg   = reg,
        .width = width
    };
}

[[nodiscard]]
MemoryOperand createGuestRegisterMemory(
    std::size_t offset
) {
    MemoryOperand memory{};

    memory.base = physicalRegister(
        CPU_STATE_REG,
        RegisterWidth::X
    );

    ImmediateMemoryOffsetOperand immediate{};

    immediate.mode  = AddressingMode::Offset;
    immediate.value = static_cast<std::int64_t>(offset);

    memory.offset = immediate;

    return memory;
}

[[nodiscard]]
MemoryOperand createGuestMemory(
    const RegisterOperand& address
) {
    MemoryOperand memory{};

    memory.base = physicalRegister(
        GUEST_MEMORY_REG,
        RegisterWidth::X
    );

    ExtendedRegisterOperand extended{};

    extended.reg        = address;
    extended.extendType = ExtendedRegisterType::UXTW;
    extended.shamt      = 0;

    memory.offset = extended;

    return memory;
}

[[nodiscard]]
bool isMemoryOpcode(
    InstructionOpcode opcode
) noexcept {
    switch (opcode) {
        case O::LDR:
        case O::LDRB:
        case O::LDRH:
        case O::LDRSB:
        case O::LDRSH:
        case O::STR:
        case O::STRB:
        case O::STRH:
            return true;

        default:
            return false;
    }
}

[[nodiscard]]
PassResult invalidInstruction(
    std::size_t index
) {
    return std::unexpected(
        PassError {
            E::InvalidInstruction,
            index
        }
    );
}

}


PassResult
ARM64MemoryLoweringPass::run(
    ARM64MachineIRBlock& block
) {
    if (registersOffset_ % GUEST_REGISTER_SIZE != 0 ||
        registersOffset_ >
            (4095 - GUEST_REGISTER_COUNT + 1) *
            GUEST_REGISTER_SIZE) {

        return std::unexpected(
            PassError {
                E::InvalidBlock,
                std::nullopt
            }
        );
    }

    const auto instructions =
        std::as_const(block).getInstructions();

    ARM64MachineIRBlock::Instructions lowered;

    lowered.reserve(instructions.size());

    for (std::size_t index = 0;
         index < instructions.size();
         ++index) {

        const auto& instruction = instructions[index];

        const auto opcode   = instruction.getOpcode();
        const auto layout   = instruction.getLayout();
        const auto operands = instruction.getOperands();

        switch (layout) {
            case L::REG_GUEST_REG: {
                if (operands.size() != 2 ||
                    (opcode != O::LDR &&
                     opcode != O::STR)) {

                    return invalidInstruction(index);
                }

                const auto* rt =
                    std::get_if<RegisterOperand>(
                        &operands[0]
                    );

                const auto* guest =
                    std::get_if<GuestRegisterOperand>(
                        &operands[1]
                    );

                if (!rt || !guest ||
                    rt->width != RegisterWidth::W) {

                    return invalidInstruction(index);
                }

                const auto& [id] = *guest;

                if (static_cast<std::uint64_t>(id) >=
                    GUEST_REGISTER_COUNT) {

                    return invalidInstruction(index);
                }

                if (id == 0) {
                    if (opcode == O::LDR) {
                        lowered.push_back(
                            ARM64Instruction {
                                O::MOVZ,
                                {
                                    *rt,
                                    ImmediateOperand {
                                        .value = 0
                                    }
                                }
                            }
                        );
                    }
                    else {
                        lowered.push_back(
                            ARM64Instruction {
                                O::NOP,
                                {}
                            }
                        );
                    }

                    break;
                }

                const auto offset =
                    registersOffset_ +
                    id * GUEST_REGISTER_SIZE;

                const auto memory =
                    createGuestRegisterMemory(offset);

                lowered.push_back(
                    ARM64Instruction {
                        opcode,
                        {
                            *rt,
                            memory
                        }
                    }
                );

                break;
            }

            case L::REG_GUEST_MEM: {
                if (operands.size() != 2 ||
                    !isMemoryOpcode(opcode)) {

                    return invalidInstruction(index);
                }

                const auto* rt =
                    std::get_if<RegisterOperand>(
                        &operands[0]
                    );

                const auto* guest =
                    std::get_if<GuestMemoryOperand>(
                        &operands[1]
                    );

                if (!rt || !guest ||
                    rt->width != RegisterWidth::W) {

                    return invalidInstruction(index);
                }

                const auto& [address] = *guest;


                if (address.width != RegisterWidth::W) {
                    return invalidInstruction(index);
                }

                const auto memory =
                    createGuestMemory(address);

                lowered.push_back(
                    ARM64Instruction {
                        opcode,
                        {
                            *rt,
                            memory
                        }
                    }
                );

                break;
            }

            default:
                lowered.push_back(instruction);
                continue;
        }

        if (!lowered.back().validateInstruction()) {
            return invalidInstruction(index);
        }
    }

    block.replaceInstructions(
        std::move(lowered)
    );

    return {};
}

}
}