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

[[nodiscard]]
static std::optional<ir::IRType> operandType(const ir::IROperand& operand) noexcept {
    if (operand.valueless_by_exception()) {
        return std::nullopt;
    }

    return std::visit([](const auto& value) noexcept {
        return value.type;
    }, operand);
}

[[nodiscard]]
static unsigned operandBitWidth(const ir::IROperand& operand) noexcept {
    const auto type = operandType(operand);
    return type ? irBitWidth(*type) : 0;
}

static void truncateNarrowResult(
    const RegisterOperand& rd,
    unsigned               bits,
    ARM64MachineIRBlock&   block
) {
    if (bits < 32) {
        const ImmediateOperand mask{(std::uint64_t{1} << bits) - 1};
        block.append({InstructionOpcode::AND, {rd, rd, mask}});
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

InstructionSelectionResult
ARM64InstructionSelector::select(const ir::IRBasicBlock& irBlock) {
    valueMap_.clear();
    auto block = std::make_unique<ARM64MachineIRBlock>();
    if (!irBlock.isTerminated() && irBlock.getGuestBlockSize() != 0) {
        block->setGuestFallthroughPC(irBlock.getGuestBlockEndPC());
    }

    for (const auto& instruction : irBlock.getInstructions()) {
        if (!instruction) {
            return std::unexpected(InstructionSelectionError::InvalidOperand);
        }

        SelectionResult result;
        switch (instruction->kind()) {
            case ir::IRKind::Arithmetic:
                result = selectArithmetics(*instruction, *block);
                break;
            case ir::IRKind::Logic:
                result = selectLogical(*instruction, *block);
                break;
            case ir::IRKind::Shift:
                result = selectShift(*instruction, *block);
                break;
            case ir::IRKind::BitManipulation:
                result = selectBitManipulation(*instruction, *block);
                break;
            case ir::IRKind::ReadRegister:
                result = selectReadRegister(*instruction, *block);
                break;
            case ir::IRKind::WriteRegister:
                result = selectWriteRegister(*instruction, *block);
                break;
            case ir::IRKind::Load:
                result = selectLoad(*instruction, *block);
                break;
            case ir::IRKind::Store:
                result = selectStore(*instruction, *block);
                break;
            case ir::IRKind::Compare:
                result = selectCompare(*instruction, *block);
                break;
            case ir::IRKind::Branch:
                result = selectBranch(*instruction, *block);
                break;
            case ir::IRKind::Jump:
                result = selectJump(*instruction, *block);
                break;
            case ir::IRKind::System:
                result = selectSystem(*instruction, *block);
                break;
            default:
                return std::unexpected(
                    InstructionSelectionError::UnsupportedInstruction
                );
        }

        if (!result) {
            return std::unexpected(result.error());
        }
    }

    return block;
}

bool
ARM64InstructionSelector::hasSSAValue(
    const IRValueId& id
) const noexcept {
    return valueMap_.contains(id);
}

ARM64InstructionSelector::RegisterSelectionResult
ARM64InstructionSelector::defineSSAValue(
    const ir::IRValue&   value,
    const RegisterWidth& width,
    ARM64MachineIRBlock& block
) {
    if (hasSSAValue(value.id)) {
        return std::unexpected(
            InstructionSelectionError::DuplicateSSAValue
        );
    }

    RegisterOperand reg = block.createVirtualRegister(width);
    valueMap_.emplace(value.id, SSAValue{reg, irBitWidth(value.type)});

    return reg;
}

ARM64InstructionSelector::RegisterSelectionResult
ARM64InstructionSelector::resolveSSAValue(
    const ir::IRValue& value
) const {
    const auto it = valueMap_.find(value.id);

    if (it == valueMap_.end()) {
        return std::unexpected(
            InstructionSelectionError::UndefinedSSAValue
        );
    }

    if (it->second.bits != irBitWidth(value.type)) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }

    return it->second.reg;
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
        *reg,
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
        return resolveSSAValue(*reg);
    }

    if (const auto* imm =
            std::get_if<ir::IRImmediate>(&operand)) {
        auto width = selectRegisterWidth(imm->type);

        if (!width) {
            return std::unexpected(width.error());
        }

        const auto rd = block.createVirtualRegister(*width);
        materializeImmediate(*imm, rd, block);
        return rd;
    }

    return std::unexpected(
        InstructionSelectionError::InvalidOperand
    );
}

void
ARM64InstructionSelector::materializeImmediate(
    const ir::IRImmediate& immediate,
    const RegisterOperand& rd,
    ARM64MachineIRBlock&   block
) {
    const auto immediateBits = irBitWidth(immediate.type);
    const auto value = immediateBits == 64
        ? immediate.value
        : immediate.value & ((std::uint64_t{1} << immediateBits) - 1);
    const auto bits = static_cast<unsigned>(rd.width);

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
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectArithmetics(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    using ir::ArithmeticOp;
    using ir::IRArithmeticInstruction;
    using O = InstructionOpcode;

    const auto& arithmetic =
        static_cast<const IRArithmeticInstruction&>(
            instruction
        );

    const auto operation = arithmetic.getOperation();
    const auto& sources     = arithmetic.getSources();
    const auto& destination = arithmetic.getDestination();

    if (sources.size() != 2 ||
        !destination) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    const auto bits = irBitWidth(destination->type);
    if (operandBitWidth(sources[0]) != bits ||
        operandBitWidth(sources[1]) != bits) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }
    if (bits != 32 && operation != ArithmeticOp::ADD && operation != ArithmeticOp::SUB) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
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

    switch (operation) {
        case ArithmeticOp::ADD:
        case ArithmeticOp::SUB:
            block.append({operation == ArithmeticOp::ADD ? O::ADD : O::SUB,
                          {*rd, *rn, *rm}});
            truncateNarrowResult(*rd, bits, block);
            break;
        case ArithmeticOp::MUL:
            block.append({O::MUL, {*rd, *rn, *rm}});
            break;
        case ArithmeticOp::SMIN:
        case ArithmeticOp::UMIN:
        case ArithmeticOp::SMAX:
        case ArithmeticOp::UMAX: {
            const bool isMin = operation == ArithmeticOp::SMIN || operation == ArithmeticOp::UMIN;
            const bool isSigned = operation == ArithmeticOp::SMIN || operation == ArithmeticOp::SMAX;
            const auto condition = isSigned
                ? (isMin ? ConditionCode::LT : ConditionCode::GE)
                : (isMin ? ConditionCode::CC : ConditionCode::CS);
            block.append({O::CMP, {*rn, *rm}});
            block.append({O::CSEL, {*rd, *rn, *rm, ConditionOperand{condition}}});
            break;
        }
        case ArithmeticOp::MUL_HIGH_SIGNED:
        case ArithmeticOp::MUL_HIGH_UNSIGNED:
        case ArithmeticOp::MUL_HIGH_SIGNED_UNSIGNED: {
            const bool mixed = operation == ArithmeticOp::MUL_HIGH_SIGNED_UNSIGNED;
            const auto product = block.createVirtualRegister(RegisterWidth::X);
            const auto high = mixed ? block.createVirtualRegister(RegisterWidth::W) : *rd;
            const RegisterOperand highX{high.reg, RegisterWidth::X};
            block.append({operation == ArithmeticOp::MUL_HIGH_SIGNED ? O::SMULL : O::UMULL,
                          {product, *rn, *rm}});
            block.append({O::LSR, {highX, product, ImmediateOperand{32}}});

            if (mixed) {
                const auto signMask = block.createVirtualRegister(RegisterWidth::W);
                const auto correction = block.createVirtualRegister(RegisterWidth::W);
                block.append({O::ASR, {signMask, *rn, ImmediateOperand{31}}});
                block.append({O::AND, {correction, signMask, *rm}});
                block.append({O::SUB, {*rd, high, correction}});
            }
            break;
        }
        case ArithmeticOp::SDIV:
        case ArithmeticOp::UDIV:
        case ArithmeticOp::SREM:
        case ArithmeticOp::UREM: {
            const bool isSigned = operation == ArithmeticOp::SDIV ||
                                  operation == ArithmeticOp::SREM;
            const auto quotient = block.createVirtualRegister(RegisterWidth::W);
            block.append({isSigned ? O::SDIV : O::UDIV, {quotient, *rn, *rm}});

            if (operation == ArithmeticOp::SREM || operation == ArithmeticOp::UREM) {
                block.append({O::MSUB, {*rd, quotient, *rm, *rn}});
            } else {
                const auto divisorIsZero = block.createVirtualRegister(RegisterWidth::W);
                block.append({O::CMP, {*rm, ImmediateOperand{0}}});
                block.append({O::CSET, {divisorIsZero, ConditionOperand{ConditionCode::EQ}}});
                block.append({O::SUB, {*rd, quotient, divisorIsZero}});
            }
            break;
        }
        default:
            return std::unexpected(InstructionSelectionError::UnsupportedInstruction);
    }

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

        case LogicOp::AND_NOT:
            opcode = InstructionOpcode::BIC;
            break;

        case LogicOp::OR_NOT:
            opcode = InstructionOpcode::ORN;
            break;

        case LogicOp::XNOR:
            opcode = InstructionOpcode::EON;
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

    const auto bits = irBitWidth(destination->type);
    if (operandBitWidth(sources[0]) != bits ||
        operandBitWidth(sources[1]) != bits) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }
    if (bits != 32 && (opcode == InstructionOpcode::BIC ||
                       opcode == InstructionOpcode::ORN ||
                       opcode == InstructionOpcode::EON)) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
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
            if (params.type != ShiftType::LOGICAL &&
                params.type != ShiftType::ARITHMETIC &&
                params.type != ShiftType::ROTATE) {
                return std::unexpected(
                    InstructionSelectionError::UnsupportedOperation
                );
            }
            opcode = params.type == ShiftType::ROTATE
                ? InstructionOpcode::RORV : InstructionOpcode::LSL;
            break;

        case ShiftDirection::RIGHT:
            switch (params.type) {
                case ShiftType::LOGICAL:
                    opcode = InstructionOpcode::LSR;
                    break;

                case ShiftType::ARITHMETIC:
                    opcode = InstructionOpcode::ASR;
                    break;

                case ShiftType::ROTATE:
                    opcode = InstructionOpcode::RORV;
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

    const auto bits = irBitWidth(destination->type);
    if (operandBitWidth(sources[0]) != bits) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }
    if (opcode == InstructionOpcode::RORV &&
        (bits != 32 || operandBitWidth(sources[1]) != bits)) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
    }

    const auto* immediate = std::get_if<ir::IRImmediate>(&sources[1]);
    if (immediate && irBitWidth(immediate->type) == 0) {
        return std::unexpected(InstructionSelectionError::UnsupportedType);
    }
    if (immediate && immediate->value >= bits) {
        return std::unexpected(
            InstructionSelectionError::InvalidImmediate
        );
    }

    const auto rn = selectSource(sources[0], block);
    if (!rn) {
        return std::unexpected(rn.error());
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

    const auto rd = defineSSAValue(*destination, *width, block);
    if (!rd) {
        return std::unexpected(rd.error());
    }

    if (opcode == InstructionOpcode::RORV) {
        using O = InstructionOpcode;
        const RegisterOperand zero{PhysicalRegister{31, RegisterType::ZR}, RegisterWidth::W};
        const bool left = params.direction == ShiftDirection::LEFT;
        if (immediate) {
            const auto rotation = left ? (32 - immediate->value) % 32 : immediate->value;
            const ShiftedRegisterOperand rotated{
                *rn, ShiftedRegisterType::ROR, static_cast<std::uint8_t>(rotation)
            };
            block.append({O::ORR, {*rd, zero, rotated}});
        } else {
            auto rotation = std::get<RegisterOperand>(amount);
            if (left) {
                const auto negated = block.createVirtualRegister(RegisterWidth::W);
                block.append({O::SUB, {negated, zero, rotation}});
                rotation = negated;
            }
            block.append({O::RORV, {*rd, *rn, rotation}});
        }
        return {};
    }

    if (bits < 32 && opcode == InstructionOpcode::ASR) {
        // Align the guest sign bit with bit 31, then recover the low-width result.
        const ImmediateOperand padding{32 - bits};
        block.append({InstructionOpcode::LSL, {*rd, *rn, padding}});
        block.append({InstructionOpcode::ASR, {*rd, *rd, amount}});
        block.append({InstructionOpcode::LSR, {*rd, *rd, padding}});
        return {};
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

    if (opcode == InstructionOpcode::LSL) {
        truncateNarrowResult(*rd, bits, block);
    }
    return {};
}

namespace {

void emitPopulationCount(
    ARM64MachineIRBlock& block,
    const RegisterOperand& rd,
    const RegisterOperand& source
) {
    using O = InstructionOpcode;
    const auto pairs = block.createVirtualRegister(RegisterWidth::W);
    const auto low = block.createVirtualRegister(RegisterWidth::W);
    const auto high = block.createVirtualRegister(RegisterWidth::W);
    const auto nibbles = block.createVirtualRegister(RegisterWidth::W);
    const auto bytes = block.createVirtualRegister(RegisterWidth::W);
    const auto byteWeights = block.createVirtualRegister(RegisterWidth::W);
    const auto sum = block.createVirtualRegister(RegisterWidth::W);
    const ImmediateOperand pairMask{0x55555555};
    const ImmediateOperand nibbleMask{0x33333333};

    // Sum adjacent bits, then combine the counts into nibbles and bytes.
    block.append({O::LSR, {high, source, ImmediateOperand{1}}});
    block.append({O::AND, {high, high, pairMask}});
    block.append({O::SUB, {pairs, source, high}});
    block.append({O::LSR, {high, pairs, ImmediateOperand{2}}});
    block.append({O::AND, {low, pairs, nibbleMask}});
    block.append({O::AND, {high, high, nibbleMask}});
    block.append({O::ADD, {nibbles, low, high}});
    const ShiftedRegisterOperand upperNibbles{nibbles, ShiftedRegisterType::LSR, 4};
    block.append({O::ADD, {bytes, nibbles, upperNibbles}});
    block.append({O::AND, {bytes, bytes, ImmediateOperand{0x0f0f0f0f}}});

    // The high byte of the product is the sum of the four byte counts.
    const RegisterOperand zero{PhysicalRegister{31, RegisterType::ZR}, RegisterWidth::W};
    block.append({O::ORR, {byteWeights, zero, ImmediateOperand{0x01010101}}});
    block.append({O::MUL, {sum, bytes, byteWeights}});
    block.append({O::LSR, {rd, sum, ImmediateOperand{24}}});
}

void emitOrCombineBytes(
    ARM64MachineIRBlock& block,
    const RegisterOperand& rd,
    const RegisterOperand& source
) {
    using O = InstructionOpcode;
    const auto mask = block.createVirtualRegister(RegisterWidth::W);
    const auto highBits = block.createVirtualRegister(RegisterWidth::W);
    const auto lowBits = block.createVirtualRegister(RegisterWidth::W);
    const RegisterOperand zero{PhysicalRegister{31, RegisterType::ZR}, RegisterWidth::W};
    const ImmediateOperand lowMask{0x7f7f7f7f};

    // Set each high bit if any of its byte's low seven bits or its high bit is set.
    block.append({O::ORR, {mask, zero, lowMask}});
    block.append({O::AND, {highBits, source, lowMask}});
    block.append({O::ADD, {highBits, highBits, mask}});
    block.append({O::ORR, {highBits, highBits, source}});
    block.append({O::AND, {highBits, highBits, ImmediateOperand{0x80808080}}});
    // Subtracting 1 from each set high bit fills that byte's low seven bits.
    const ShiftedRegisterOperand byteIndicators{highBits, ShiftedRegisterType::LSR, 7};
    block.append({O::SUB, {lowBits, highBits, byteIndicators}});
    block.append({O::ORR, {rd, highBits, lowBits}});
}

}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectBitManipulation(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    using O = InstructionOpcode;
    using B = ir::BitManipulationOp;

    const auto& operation = static_cast<const ir::IRBitManipulationInstruction&>(instruction);
    const auto sources = operation.getSources();
    const auto destination = operation.getDestination();
    if (sources.size() != 1 || !destination) {
        return std::unexpected(InstructionSelectionError::InvalidOperandsLayout);
    }
    if (irBitWidth(destination->type) != 32 || operandBitWidth(sources[0]) != 32) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
    }

    const auto rn = selectSource(sources[0], block);
    if (!rn) {
        return std::unexpected(rn.error());
    }
    const auto rd = selectDestination(*destination, block);
    if (!rd) {
        return std::unexpected(rd.error());
    }

    switch (operation.getOperation()) {
        case B::COUNT_LEADING_ZEROS:
            block.append({O::CLZ, {*rd, *rn}});
            break;
        case B::COUNT_TRAILING_ZEROS: {
            const auto reversed = block.createVirtualRegister(RegisterWidth::W);
            block.append({O::RBIT, {reversed, *rn}});
            block.append({O::CLZ, {*rd, reversed}});
            break;
        }
        case B::POPULATION_COUNT:
            emitPopulationCount(block, *rd, *rn);
            break;
        case B::SIGN_EXTEND_BYTE:
        case B::SIGN_EXTEND_HALFWORD: {
            const ImmediateOperand shift{operation.getOperation() == B::SIGN_EXTEND_BYTE ? 24u : 16u};
            block.append({O::LSL, {*rd, *rn, shift}});
            block.append({O::ASR, {*rd, *rd, shift}});
            break;
        }
        case B::ZERO_EXTEND_HALFWORD:
            block.append({O::AND, {*rd, *rn, ImmediateOperand{0xffff}}});
            break;
        case B::OR_COMBINE_BYTES:
            emitOrCombineBytes(block, *rd, *rn);
            break;
        case B::REVERSE_BYTES:
            block.append({O::REV, {*rd, *rn}});
            break;
        default:
            return std::unexpected(InstructionSelectionError::UnsupportedOperation);
    }
    return {};
}

ARM64InstructionSelector::ConditionOperandSelectionResult
ARM64InstructionSelector::selectCondition(
    ir::CompareOp    condition,
    const IROperand& lhs,
    const IROperand& rhs
) const noexcept {
    using ir::CompareOp;

    const auto lhsType = operandType(lhs);
    const auto rhsType = operandType(rhs);
    if (!lhsType || !rhsType) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperand
        );
    }

    const auto bits = irBitWidth(*lhsType);
    if ((bits != 32 && bits != 64) || irBitWidth(*rhsType) != bits) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }

    if (lhsType != rhsType &&
        condition != CompareOp::EQUAL && condition != CompareOp::NOTEQUAL) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperand
        );
    }

    const bool isSigned = *lhsType == IRType::I32 || *lhsType == IRType::I64;
    switch (condition) {
        case CompareOp::EQUAL:
            return ConditionOperand{ConditionCode::EQ};
        case CompareOp::NOTEQUAL:
            return ConditionOperand{ConditionCode::NE};
        case CompareOp::LESS:
            return ConditionOperand{
                isSigned ? ConditionCode::LT : ConditionCode::CC
            };
        case CompareOp::LESSEQUAL:
            return ConditionOperand{
                isSigned ? ConditionCode::LE : ConditionCode::LS
            };
        case CompareOp::GREATER:
            return ConditionOperand{
                isSigned ? ConditionCode::GT : ConditionCode::HI
            };
        case CompareOp::GREATEREQUAL:
            return ConditionOperand{
                isSigned ? ConditionCode::GE : ConditionCode::CS
            };
    }

    return std::unexpected(
        InstructionSelectionError::UnsupportedOperation
    );
}

std::expected<GuestBranchTargetOperand, InstructionSelectionError>
ARM64InstructionSelector::selectBranchTarget(
    const IROperand&     operand,
    ARM64MachineIRBlock& block
) {
    const auto bits = operandBitWidth(operand);
    if (bits != 32 && bits != 64) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandWidth
        );
    }

    if (const auto* immediate = std::get_if<ir::IRImmediate>(&operand)) {
        const GuestBranchTargetOperand target{
            GuestBranchTargetOperand::ImmediateTarget{
                immediate->value,
                static_cast<RegisterWidth>(bits)
            }
        };
        if (!target.isValid()) {
            return std::unexpected(
                InstructionSelectionError::InvalidImmediate
            );
        }
        return target;
    }

    const auto reg = selectSource(operand, block);
    if (!reg) {
        return std::unexpected(reg.error());
    }

    return GuestBranchTargetOperand{*reg};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectBranch(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    const auto& branch = static_cast<const ir::IRBranchInstruction&>(instruction);
    const auto sources = branch.getSources();
    if (sources.size() != 4) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    const auto& params = branch.getParameters();
    if (!std::holds_alternative<ir::IRImmediate>(params.takenTarget) ||
        !std::holds_alternative<ir::IRImmediate>(params.notTakenTarget)) {
        return std::unexpected(
            InstructionSelectionError::UnsupportedOperation
        );
    }

    const auto condition = selectCondition(
        params.condition,
        sources[0],
        sources[1]
    );

    if (!condition) {
        return std::unexpected(condition.error());
    }

    const auto taken = selectBranchTarget(params.takenTarget, block);
    if (!taken) {
        return std::unexpected(taken.error());
    }

    const auto fallthrough = selectBranchTarget(params.notTakenTarget, block);
    if (!fallthrough) {
        return std::unexpected(fallthrough.error());
    }

    const auto lhs = selectSource(sources[0], block);
    if (!lhs) {
        return std::unexpected(lhs.error());
    }

    const auto rhs = selectSource(sources[1], block);
    if (!rhs) {
        return std::unexpected(rhs.error());
    }

    block.append({InstructionOpcode::CMP, {*lhs, *rhs}});
    block.append({InstructionOpcode::B_COND, {*condition, *taken}});
    block.append({InstructionOpcode::B, {*fallthrough}});
    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectJump(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    const auto& jump =
        static_cast<const ir::IRJumpInstruction&>(instruction);

    const auto sources      = jump.getSources();
    const auto linkRegister = jump.getLinkRegister();

    if (sources.size() != (linkRegister ? 2u : 1u)) {
        return std::unexpected(InstructionSelectionError::InvalidOperandsLayout);
    }

    const auto target = selectBranchTarget(sources.front(), block);
    if (!target) {
        return std::unexpected(target.error());
    }

    if (linkRegister && linkRegister->id != 0) {
        const auto* value = std::get_if<ir::IRValue>(&sources[1]);
        if (!value) {
            return std::unexpected(InstructionSelectionError::InvalidOperand);
        }

        const auto result = selectWriteRegister(
            ir::IRWriteRegisterInstruction{*value, *linkRegister},
            block
        );
        if (!result) {
            return std::unexpected(result.error());
        }
    }

    const auto opcode = std::holds_alternative<RegisterOperand>(target->target)
        ? InstructionOpcode::BR : InstructionOpcode::B;
    block.append({opcode, {*target}});
    return {};
}

ARM64InstructionSelector::RegisterSelectionResult
ARM64InstructionSelector::selectAddress(
    const IROperand&     operand,
    ARM64MachineIRBlock& block
) {
    const auto bits = operandBitWidth(operand);
    if (bits != 32 && bits != 64) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
    }

    return selectSource(operand, block);
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectReadRegister(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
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

    const auto bits = irBitWidth(source.type);
    if ((bits != 32 && bits != 64) ||
        irBitWidth(destination->type) != bits) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
    }

    const auto width = static_cast<RegisterWidth>(bits);
    const auto rd = defineSSAValue(*destination, width, block);
    if (!rd) {
        return std::unexpected(rd.error());
    }

    block.append(
        ARM64Instruction {
            InstructionOpcode::LDR,
            {
                *rd,
                GuestRegisterOperand{source.id}
            }
        }
    );

    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectWriteRegister(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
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
    if (!source) {
        return std::unexpected(InstructionSelectionError::InvalidOperand);
    }

    const auto bits = irBitWidth(destination.type);
    if ((bits != 32 && bits != 64) ||
        irBitWidth(source->type) != bits) {
        return std::unexpected(InstructionSelectionError::InvalidOperandWidth);
    }

    const auto rt = selectSource(sources.front(), block);
    if (!rt) {
        return std::unexpected(rt.error());
    }

    block.append(
        ARM64Instruction {
            InstructionOpcode::STR,
            {
                *rt,
                GuestRegisterOperand{destination.id}
            }
        }
    );

    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectLoad(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    const auto& load = static_cast<const ir::IRLoadInstruction&>(instruction);
    const auto params = load.getParameters();
    const auto sources = load.getSources();
    const auto destination = load.getDestination();

    if (sources.size() != 1 || !destination) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    const auto accessBits = irBitWidth(params.accessType);
    const auto destinationBits = irBitWidth(destination->type);
    if (accessBits == 0 || destinationBits == 0) {
        return std::unexpected(
            InstructionSelectionError::UnsupportedType
        );
    }

    using ir::LoadExtension;
    const bool signExtend = params.extension == LoadExtension::SIGN;
    const bool supported =
        (params.extension == LoadExtension::NONE && destinationBits == accessBits) ||
        (params.extension == LoadExtension::ZERO && destinationBits > accessBits) ||
        (signExtend && accessBits < 32 &&
         (destinationBits == 32 || destinationBits == 64));
    if (!supported) {
        return std::unexpected(
            InstructionSelectionError::UnsupportedOperation
        );
    }

    auto opcode = InstructionOpcode::LDR;
    if (accessBits == 8) {
        opcode = signExtend ? InstructionOpcode::LDRSB : InstructionOpcode::LDRB;
    } else if (accessBits == 16) {
        opcode = signExtend ? InstructionOpcode::LDRSH : InstructionOpcode::LDRH;
    }

    const auto address = selectAddress(sources.front(), block);
    if (!address) {
        return std::unexpected(address.error());
    }

    const auto rd = selectDestination(*destination, block);
    if (!rd) {
        return std::unexpected(rd.error());
    }

    auto rt = *rd;
    if (!signExtend && accessBits < 64) {
        rt.width = RegisterWidth::W;
    }

    block.append(
        ARM64Instruction{
            opcode,
            {
                rt,
                GuestMemoryOperand{
                    *address
                }
            }
        }
    );

    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectStore(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    const auto& store = static_cast<const ir::IRStoreInstruction&>(instruction);
    const auto& params = store.getParameters();
    const auto sources = store.getSources();

    if (sources.size() != 2) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    const auto accessBits = irBitWidth(params.accessType);
    const auto sourceBits = operandBitWidth(sources[0]);
    if (accessBits == 0 || sourceBits == 0) {
        return std::unexpected(
            InstructionSelectionError::UnsupportedType
        );
    }

    if (params.extension != ir::StoreExtension::NONE || sourceBits < accessBits) {
        return std::unexpected(
            InstructionSelectionError::UnsupportedOperation
        );
    }

    auto opcode = InstructionOpcode::STR;
    if (accessBits == 8) {
        opcode = InstructionOpcode::STRB;
    } else if (accessBits == 16) {
        opcode = InstructionOpcode::STRH;
    }

    auto rt = selectSource(sources[0], block);
    if (!rt) {
        return std::unexpected(rt.error());
    }

    const auto address = selectAddress(sources[1], block);
    if (!address) {
        return std::unexpected(address.error());
    }

    rt->width = accessBits == 64 ? RegisterWidth::X : RegisterWidth::W;
    block.append(
        ARM64Instruction{
            opcode,
            {
                *rt,
                GuestMemoryOperand{
                    *address
                }
            }
        }
    );

    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectCompare(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    using ir::IRCompareInstruction;

    const auto& compare =
        static_cast<const IRCompareInstruction&>(
            instruction
        );

    const auto sources     = compare.getSources();
    const auto destination = compare.getDestination();

    if (sources.size() != 2 ||
        !destination.has_value()) {
        return std::unexpected(
            InstructionSelectionError::InvalidOperandsLayout
        );
    }

    const auto condition = selectCondition(
        compare.getOperation(),
        sources[0],
        sources[1]
    );

    if (!condition) {
        return std::unexpected(condition.error());
    }

    const auto rn = selectSource(sources[0], block);

    if (!rn) {
        return std::unexpected(rn.error());
    }

    const auto rm = selectSource(sources[1], block);

    if (!rm) {
        return std::unexpected(rm.error());
    }

    const auto rd = selectDestination(*destination, block);

    if (!rd) {
        return std::unexpected(rd.error());
    }

    block.append(
        ARM64Instruction {
            InstructionOpcode::CMP,
            {
                *rn,
                *rm
            }
        }
    );

    block.append(
        ARM64Instruction {
            InstructionOpcode::CSET,
            {
                *rd,
                *condition
            }
        }
    );

    return {};
}

ARM64InstructionSelector::SelectionResult
ARM64InstructionSelector::selectSystem(
    const IRInstruction& instruction,
    ARM64MachineIRBlock& block
) {
    using ir::SystemOp;

    const auto& system =
        static_cast<const ir::IRSystemInstruction&>(
            instruction
        );

    const auto sources = system.getSources();

    switch (system.getOperation()) {
        case SystemOp::LOAD_IMMEDIATE: {
            const auto destination =
                system.getDestination();

            if (sources.size() != 1 || !destination) {
                return std::unexpected(
                    InstructionSelectionError::InvalidOperandsLayout
                );
            }

            const auto* immediate =
                std::get_if<ir::IRImmediate>(&sources[0]);

            if (!immediate) {
                return std::unexpected(
                    InstructionSelectionError::InvalidOperand
                );
            }

            if (irBitWidth(destination->type) !=
                irBitWidth(immediate->type)) {
                return std::unexpected(
                    InstructionSelectionError::InvalidOperandWidth
                );
            }

            const auto rd =
                selectDestination(*destination, block);

            if (!rd) {
                return std::unexpected(rd.error());
            }

            materializeImmediate(*immediate, *rd, block);

            return {};
        }

        case SystemOp::ENVIRONMENT_CALL: {
            if (sources.size() != 2 ||
                system.getDestination().has_value()) {
                return std::unexpected(
                    InstructionSelectionError::InvalidOperandsLayout
                );
            }

            const auto* instructionPC =
                std::get_if<ir::IRImmediate>(&sources[0]);

            const auto* resumePC =
                std::get_if<ir::IRImmediate>(&sources[1]);

            if (!instructionPC || !resumePC) {
                return std::unexpected(
                    InstructionSelectionError::InvalidOperand
                );
            }

            const auto bits =
                irBitWidth(instructionPC->type);

            if ((bits != 32 && bits != 64) ||
                irBitWidth(resumePC->type) != bits) {
                return std::unexpected(
                    InstructionSelectionError::InvalidOperandWidth
                );
            }

            const GuestSyscallOperand syscall {
                instructionPC->value,
                resumePC->value,
                static_cast<RegisterWidth>(bits)
            };

            if (!syscall.isValid()) {
                return std::unexpected(
                    InstructionSelectionError::InvalidImmediate
                );
            }

            block.append({
                InstructionOpcode::RET,
                {syscall}
            });

            return {};
        }
    }

    return std::unexpected(
        InstructionSelectionError::UnsupportedOperation
    );
}

}
}
