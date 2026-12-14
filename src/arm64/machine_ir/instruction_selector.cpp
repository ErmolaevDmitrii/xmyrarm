#include "arm64/machine_ir/instruction_selector.hpp"

namespace xmyrarm {
namespace arm64 {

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

}
}
