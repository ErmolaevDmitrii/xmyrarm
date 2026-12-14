#include "arm64/machine_ir/instruction_selector.hpp"

namespace xmyrarm {
namespace arm64 {

[[nodiscard]]
static constexpr unsigned irBitWidth(ir::IRType type) noexcept {
    switch (type) {
        case ir::IRType::I8:
        case ir::IRType::U8:
            return 8;
        case ir::IRType::I16:
        case ir::IRType::U16:
            return 16;
        case ir::IRType::I32:
        case ir::IRType::U32:
            return 32;
        case ir::IRType::I64:
        case ir::IRType::U64:
            return 64;
        default:
            return 0;
    }
}

std::expected<RegisterWidth, InstructionSelectionError>
ARM64InstructionSelector::selectRegisterWidth(
    const IRType& type
) const noexcept {
    const auto bits = irBitWidth(type);
    if (bits == 0) {
        return std::unexpected(InstructionSelectionError::UnsupportedType);
    }

    return bits == 64 ? RegisterWidth::X : RegisterWidth::W;
}

bool
ARM64InstructionSelector::hasSSAValue(
    const IRValueId& id
) const noexcept {
    return valueMap_.contains(id);
}

ARM64InstructionSelector::RegisterSelectionResult
ARM64InstructionSelector::defineSSAValue(
    const IRValueId&     id,
    const RegisterWidth& width,
    ARM64MachineIRBlock& block
) {
    if (hasSSAValue(id)) {
        return std::unexpected(
            InstructionSelectionError::DuplicateSSAValue
        );
    }

    RegisterOperand reg = block.createVirtualRegister(width);
    valueMap_.emplace(id, reg);

    return reg;
}

ARM64InstructionSelector::RegisterSelectionResult
ARM64InstructionSelector::resolveSSAValue(
    const IRValueId& id
) const {
    const auto it = valueMap_.find(id);

    if (it == valueMap_.end()) {
        return std::unexpected(
            InstructionSelectionError::UndefinedSSAValue
        );
    }

    return it->second;
}

ARM64InstructionSelector::RegisterSelectionResult
ARM64InstructionSelector::selectDestination(
    const IROperand&     operand,
    ARM64MachineIRBlock& block
) {
    const auto* reg = std::get_if<ir::IRValue>(&operand);

    if (reg == nullptr) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperand
        );
    }

    auto width = selectRegisterWidth(reg->type);

    if (!width) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }

    return defineSSAValue(
        reg->id,
        *width,
        block
    );
}

[[nodiscard]]
ARM64InstructionSelector::RegisterSelectionResult
ARM64InstructionSelector::selectSource(
    const IROperand&     operand,
    ARM64MachineIRBlock& block
) {
    if (const auto* reg =
            std::get_if<ir::IRValue>(&operand)) {
        const auto result = resolveSSAValue(reg->id);

        if (!result) {
            return std::unexpected(result.error());
        }

        auto width = selectRegisterWidth(reg->type);

        if (!width) {
            return std::unexpected(width.error());
        }

        if (result->width != *width) {
            return std::unexpected(
                InstructionSelectionError::InvalidOperandWidth
            );
        }

        return *result;
    }

    if (const auto* imm =
            std::get_if<ir::IRImmediate>(&operand)) {
        auto width = selectRegisterWidth(imm->type);

        if (!width) {
            return std::unexpected(width.error());
        }

        std::uint64_t value = imm->value;

        switch(imm->type) {
            case IRType::I8:
            case IRType::U8:
                value &= 0xFF;
                break;

            case IRType::I16:
            case IRType::U16:
                value &= 0xFFFF;
                break;

            case IRType::I32:
            case IRType::U32:
                value &= 0xFFFFFFFF;
                break;

            default:
                break;
        }

        return materializeImmediate(
            value,
            *width,
            block
        );
    }

    return std::unexpected(
        InstructionSelectionError::InvalidOperand
    );
}

[[nodiscard]]
ARM64InstructionSelector::RegisterSelectionResult
ARM64InstructionSelector::materializeImmediate(
    const std::uint64_t& value,
    const RegisterWidth& width,
    ARM64MachineIRBlock& block
) {
    const unsigned bits = static_cast<unsigned>(width);

    if (bits != 32 && bits != 64) {
        return std::unexpected(
            InstructionSelectionError::UnsupportedType
        );
    }

    RegisterOperand rd = block.createVirtualRegister(width);
    block.append(
        ARM64Instruction {
            InstructionOpcode::MOVZ,
            {
                rd,
                ImmediateOperand {
                    .value = value & 0xFFFF
                }
            }
        }
    );

    for (unsigned shift = 16; shift < bits; shift += 16) {
        const auto chunk = (value >> shift) & 0xFFFF;

        if (chunk == 0) {
            continue;
        }

        block.append(
            ARM64Instruction {
                InstructionOpcode::MOVK,
                {
                    rd,
                    ImmediateOperand {
                        .value = chunk
                    },
                    ImmediateOperand {
                        .value = shift
                    }
                }
            }
        );
    }

    return rd;
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectArithmetics(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    using ir::ArithmeticOp;
    using ir::IRArithmeticInstruction;

    const auto& arithmetic =
        static_cast<const IRArithmeticInstruction&>(
            instruction
        );

    InstructionOpcode opcode;

    switch (arithmetic.getOperation()) {
        case ArithmeticOp::ADD:
            opcode = InstructionOpcode::ADD;
            break;

        case ArithmeticOp::SUB:
            opcode = InstructionOpcode::SUB;
            break;

        default:
            return std::unexpected(
                InstructionSelectionError::UnsupportedInstruction
            );
    }

    const auto& sources      = arithmetic.getSources();
    const auto& destination = arithmetic.getDestination();

    if (sources.size() != 2 ||
        !destination) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    auto rn = selectSource(sources[0], block);

    if (!rn) {
        return std::unexpected(rn.error());
    }

    auto rm = selectSource(sources[1], block);

    if (!rm) {
        return std::unexpected(rm.error());
    }

    auto rd = selectDestination(*destination, block);

    if (!rd) {
        return std::unexpected(rd.error());
    }

    if (rd->width != rn->width ||
        rd->width != rm->width) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }

    block.append(
        ARM64Instruction {
            opcode,
            {
                *rd,
                *rn,
                *rm
            }
        }
    );

    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectLogical(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    using ir::LogicOp;
    using ir::IRLogicInstruction;

    const auto& logical =
        static_cast<const IRLogicInstruction&>(
            instruction
        );

    InstructionOpcode opcode;

    switch (logical.getOperation()) {
        case LogicOp::AND:
            opcode = InstructionOpcode::AND;
            break;

        case LogicOp::OR:
            opcode = InstructionOpcode::ORR;
            break;

        case LogicOp::XOR:
            opcode = InstructionOpcode::EOR;
            break;

        default:
            return std::unexpected(
                InstructionSelectionError::UnsupportedOperation
            );
    }

    const auto& sources     = logical.getSources();
    const auto& destination = logical.getDestination();

    if (sources.size() != 2 ||
        !destination) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    auto rn = selectSource(sources[0], block);

    if (!rn) {
        return std::unexpected(rn.error());
    }

    auto rm = selectSource(sources[1], block);

    if (!rm) {
        return std::unexpected(rm.error());
    }

    auto rd = selectDestination(*destination, block);

    if (!rd) {
        return std::unexpected(rd.error());
    }

    if (rd->width != rn->width ||
        rd->width != rm->width) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }

    block.append(
        ARM64Instruction {
            opcode,
            {
                *rd,
                *rn,
                *rm
            }
        }
    );

    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectShift(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::IRShiftInstruction;

    const auto& shift =
        static_cast<const IRShiftInstruction&>(
            instruction
        );

    const auto params = shift.getParameters();

    InstructionOpcode opcode;

    switch (params.direction) {
        case ShiftDirection::LEFT:
            opcode = InstructionOpcode::LSL;
            break;

        case ShiftDirection::RIGHT:
            switch (params.type) {
                case ShiftType::LOGICAL:
                    opcode = InstructionOpcode::LSR;
                    break;

                case ShiftType::ARITHMETIC:
                    opcode = InstructionOpcode::ASR;
                    break;

                default:
                    return std::unexpected(
                        InstructionSelectionError::UnsupportedOperation
                    );
            }
            break;

        default:
            return std::unexpected(
                InstructionSelectionError::UnsupportedOperation
            );
    }

    const auto sources     = shift.getSources();
    const auto destination = shift.getDestination();

    if (sources.size() != 2 ||
        !destination.has_value()) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    const auto width = selectRegisterWidth(destination->type);
    if (!width) {
        return std::unexpected(width.error());
    }

    const auto* immediate = std::get_if<ir::IRImmediate>(&sources[1]);
    if (immediate && immediate->value >= static_cast<unsigned>(*width)) {
        return std::unexpected(
            InstructionSelectionError::InvalidImmediate
        );
    }

    const auto rn = selectSource(sources[0], block);
    if (!rn) {
        return std::unexpected(rn.error());
    }

    if (rn->width != *width) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }

    Operand amount;
    if (immediate) {
        amount = ImmediateOperand{
            immediate->value
        };
    } else {
        const auto rm = selectSource(sources[1], block);
        if (!rm) {
            return std::unexpected(rm.error());
        }

        if (rm->width != *width) {
            return std::unexpected(
                InstructionSelectionError::InvalidOperandWidth
            );
        }

        amount = *rm;
    }

    const auto rd = defineSSAValue(destination->id, *width, block);
    if (!rd) {
        return std::unexpected(rd.error());
    }

    block.append(
        ARM64Instruction {
            opcode,
            {
                *rd,
                *rn,
                amount
            }
        }
    );

    return {};
}

ARM64InstructionSelector::MemorySelectionResult
ARM64InstructionSelector::createGuestRegisterMemoryOperand(
    const GuestRegisterId& registerId,
    const CPUState&        cpuState
) const noexcept {
    const auto offset = cpuState.getRegisterOffset(
        registerId
    );

    if (!offset) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperand
        );
    }

    if (!std::in_range<std::int64_t>(*offset)) {
        return std::unexpected(
            InstructionSelectionError::InvalidImmediate
        );
    }

    return MemoryOperand {
        .base = RegisterOperand{
            PhysicalRegister {
                .id   = 0,
                .type = RegisterType::GPR
            },
            RegisterWidth::X
        },
        .offset = ImmediateMemoryOffsetOperand {
            .value = static_cast<std::int64_t>(*offset),
            .mode  = AddressingMode::Offset
        }
    };
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectReadRegister(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block,
    const CPUState&      cpuState
) {
    using ir::IRReadRegisterInstruction;

    const auto& read =
        static_cast<const IRReadRegisterInstruction&>(
            instruction
        );

    const auto source      = read.getSourceGuestRegister();
    const auto destination = read.getDestination();

    if (!destination) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    const auto info = cpuState.getRegisterInfo(source.id);
    if (!info) {
        return std::unexpected(InstructionSelectionError::InvalidOperand);
    }

    const auto bits = info->bitWidth;
    if ((bits != 32 && bits != 64) ||
        irBitWidth(source.type) != bits ||
        irBitWidth(destination->type) != bits) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
    }

    auto opcode = InstructionOpcode::MOVZ;
    Operand operand = ImmediateOperand{0};
    if (!info->readsAsZero) {
        const auto memory = createGuestRegisterMemoryOperand(source.id, cpuState);
        if (!memory) {
            return std::unexpected(memory.error());
        }

        opcode = InstructionOpcode::LDR;
        operand = *memory;
    }

    const auto width = static_cast<RegisterWidth>(bits);
    const auto rd = defineSSAValue(destination->id, width, block);
    if (!rd) {
        return std::unexpected(rd.error());
    }

    block.append(
        ARM64Instruction {
            opcode,
            {
                *rd,
                operand
            }
        }
    );

    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectWriteRegister(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block,
    const CPUState&      cpuState
) {
    using ir::IRWriteRegisterInstruction;

    const auto& write =
        static_cast<const IRWriteRegisterInstruction&>(
            instruction
        );

    const auto destination = write.getDestinationGuestRegister();
    const auto sources     = write.getSources();

    if (sources.size() != 1) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    const auto* source = std::get_if<ir::IRValue>(&sources.front());
    const auto info = cpuState.getRegisterInfo(destination.id);
    if (!source || !info) {
        return std::unexpected(InstructionSelectionError::InvalidOperand);
    }

    const auto bits = info->bitWidth;
    if ((bits != 32 && bits != 64) ||
        irBitWidth(source->type) != bits ||
        irBitWidth(destination.type) != bits) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
    }

    const auto rt = selectSource(sources.front(), block);
    if (!rt) {
        return std::unexpected(rt.error());
    }

    // A hardwired zero register discards writes.
    if (info->readsAsZero) {
        return {};
    }

    const auto memory = createGuestRegisterMemoryOperand(destination.id, cpuState);
    if (!memory) {
        return std::unexpected(memory.error());
    }

    block.append(
        ARM64Instruction {
            InstructionOpcode::STR,
            {
                *rt,
                *memory
            }
        }
    );

    return {};
}

}
}
