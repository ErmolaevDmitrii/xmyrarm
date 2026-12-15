#include "interpreter/ir_interpreter.hpp"

namespace xmyrarm {
namespace interpreter {

namespace {

constexpr std::uint32_t rv32InstructionSize = 4;

[[nodiscard]]
IRExecutionError
toExecutionError(
    IRExecutionContextError error
) noexcept {
    auto code = IRExecutionErrorCode::InvalidOperand;

    switch (error) {
        case IRExecutionContextError::UndefinedSSAValue:
            code = IRExecutionErrorCode::UndefinedSSAValue;
            break;
        case IRExecutionContextError::DuplicateSSAValue:
            code = IRExecutionErrorCode::DuplicateSSAValue;
            break;
        case IRExecutionContextError::ValueTypeMismatch:
            code = IRExecutionErrorCode::SSAValueTypeMismatch;
            break;
    }

    return IRExecutionError{
        .code = code,
        .contextError = error
    };
}

[[nodiscard]]
unsigned getTypeBitWidth(IRType type) noexcept {
    switch (type) {
        case IRType::I8:
        case IRType::U8:
            return 8;

        case IRType::I16:
        case IRType::U16:
            return 16;

        case IRType::I32:
        case IRType::U32:
            return 32;

        case IRType::I64:
        case IRType::U64:
            return 64;
    }

    return 0;
}

[[nodiscard]]
std::uint64_t getTypeMask(IRType type) noexcept {
    const unsigned bits = getTypeBitWidth(type);

    if (bits == 0) {
        return 0;
    }

    if (bits == 64) {
        return UINT64_MAX;
    }

    return (UINT64_C(1) << bits) - 1;
}

[[nodiscard]]
std::uint64_t truncateToType(
    std::uint64_t value,
    IRType        type
) noexcept {
    return value & getTypeMask(type);
}

[[nodiscard]]
std::int64_t interpretSigned(
    std::uint64_t value,
    IRType        type
) noexcept {
    const unsigned bits = getTypeBitWidth(type);

    if (bits == 0) {
        return 0;
    }

    value = truncateToType(value, type);

    const std::uint64_t signBit =
        UINT64_C(1) << (bits - 1);

    if ((value & signBit) == 0) {
        return static_cast<std::int64_t>(value);
    }

    return -1 - static_cast<std::int64_t>(
        (~value) & getTypeMask(type)
    );
}

[[nodiscard]]
IRExecutionContext::GetValueResult resolveOperand(
    const IROperand&          operand,
    const IRExecutionContext& context
) {
    return std::visit(
        [&context](const auto& source) -> IRExecutionContext::GetValueResult {
            using T = std::decay_t<decltype(source)>;

            if constexpr (std::is_same_v<T, IRValue>) {
                return context.getValue(source);
            }
            else if constexpr (
                std::is_same_v<T, IRImmediate>
            ) {
                return truncateToType(
                    source.value,
                    source.type
                );
            }
        },
        operand
    );
}

[[nodiscard]]
IRExecutionContext::GetValueResult resolveAddress(
    const IROperand&          operand,
    const IRExecutionContext& context
) {
    if (const auto* immediate = std::get_if<IRImmediate>(&operand)) {
        return immediate->value;
    }

    return context.getValue(std::get<IRValue>(operand));
}

[[nodiscard]]
IRExecutionContext::DefineValueResult defineDestination(
    const IRValue&      destination,
    std::uint64_t       value,
    IRExecutionContext& context
) {
    return context.defineValue(
        destination,
        truncateToType(value, destination.type)
    );
}

[[nodiscard]]
IRInterpreter::OperandResult readGuestRegister(
    const IRGuestRegister&    reg,
    const IRExecutionContext& context
) {
    const auto& cpu = context.cpuState();

    const auto info = cpu.getRegisterInfo(reg.id);

    if (!info.has_value()) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidGuestRegister
        });
    }

    if (info->bitWidth != getTypeBitWidth(reg.type)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if (info->readsAsZero) {
        return std::uint64_t{0};
    }

    const auto value = cpu.readRegister(reg.id);

    if (!value.has_value()) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::GuestRegisterReadFailed
        });
    }

    return truncateToType(*value, reg.type);
}

[[nodiscard]]
IRInterpreter::OperationResult writeGuestRegister(
    const IRGuestRegister& reg,
    std::uint64_t          value,
    IRExecutionContext&    context
) {
    auto& cpu = context.cpuState();

    const auto info = cpu.getRegisterInfo(reg.id);

    if (!info.has_value()) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidGuestRegister
        });
    }

    if (info->bitWidth != getTypeBitWidth(reg.type)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if (info->readsAsZero) {
        return {};
    }

    const auto result = cpu.writeRegister(
        reg.id,
        truncateToType(value, reg.type)
    );

    if (result != CPUState::WriteRegisterResult::OK) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::GuestRegisterWriteFailed
        });
    }

    return {};
}

[[nodiscard]]
IRInterpreter::OperandResult readMemory(
    std::uint64_t             address,
    std::size_t               size,
    const IRExecutionContext& context
) {
    if (size == 0 || size > sizeof(std::uint64_t)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto result = context.memory().read(address, size);

    if (!result) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::GuestMemoryAccessFailed,
            .memoryError = result.error()
        });
    }

    std::uint64_t value = 0;

    for (std::size_t i = 0; i < size; ++i) {
        value |=
            static_cast<std::uint64_t>((*result)[i])
            << (i * 8);
    }

    return value;
}

[[nodiscard]]
IRInterpreter::OperationResult writeMemory(
    std::uint64_t       address,
    std::uint64_t       value,
    std::size_t         size,
    IRExecutionContext& context
) {
    if (size == 0 || size > sizeof(std::uint64_t)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto result = context.memory().write(address, size);

    if (!result) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::GuestMemoryAccessFailed,
            .memoryError = result.error()
        });
    }

    for (std::size_t i = 0; i < size; ++i) {
        (*result)[i] = static_cast<std::uint8_t>(
            value >> (i * 8)
        );
    }

    return {};
}

}

IRInterpreter::ExecutionResult
IRInterpreter::execute(
    const IRBasicBlock& block,
    IRExecutionContext& context
) const {
    const auto instructions   = block.getInstructions();
    const auto guestBlockSize = block.getGuestBlockSize();

    if (instructions.empty() || guestBlockSize == 0) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const std::uint64_t guestPC =
        context.cpuState().getPC();

    if (guestPC != block.getGuestBlockStartPC()   ||
        guestPC >= GuestMemory::addressSpaceSize  ||
        guestPC % rv32InstructionSize != 0        ||
        guestBlockSize % rv32InstructionSize != 0 ||
        guestBlockSize > GuestMemory::addressSpaceSize - guestPC) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidControlFlow
        });
    }

    context.beginBlock();

    return executeBlock(block, context);
}

IRInterpreter::ExecutionResult
IRInterpreter::executeBlock(
    const IRBasicBlock& block,
    IRExecutionContext& context
) const {
    const auto blockEndPC   = block.getGuestBlockEndPC();
    const auto instructions = block.getInstructions();

    for (std::size_t index = 0; index < instructions.size(); ++index) {
        const auto& instruction = instructions[index];

        if (!instruction) {
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::InvalidInstruction
            });
        }

        const auto instructionPC = instruction->getGuestPC();
        if (instructionPC < block.getGuestBlockStartPC() ||
            instructionPC >= blockEndPC                  ||
            instructionPC % rv32InstructionSize != 0) {
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::InvalidControlFlow
            });
        }

        context.cpuState().setPC(instructionPC);

        auto result = executeInstruction(
            *instruction,
            context
        );

        if (!result) {
            return std::unexpected(
                std::move(result.error())
            );
        }

        if (result->status != IRExecutionStatus::Continue) {
            if (index + 1 < instructions.size()) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidControlFlow
                });
            }

            return *result;
        }

        if (instruction->isTerminator()) {
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::InvalidControlFlow
            });
        }
    }

    context.cpuState().setPC(static_cast<std::uint32_t>(blockEndPC));

    return IRExecutionResult{
        .status = IRExecutionStatus::BlockCompleted
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::executeInstruction(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using K = ir::IRKind;

    const auto dispatch = [&](const auto* typedInstruction, auto handler) -> ExecutionResult {
        if (typedInstruction == nullptr) {
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::InvalidInstruction
            });
        }

        return (this->*handler)(*typedInstruction, context);
    };

    switch (instruction.kind()) {

        case K::Arithmetic:
            return dispatch(
                dynamic_cast<const ir::IRArithmeticInstruction*>(&instruction),
                &IRInterpreter::executeArithmetic
            );

        case K::ReadRegister:
            return dispatch(
                dynamic_cast<const ir::IRReadRegisterInstruction*>(&instruction),
                &IRInterpreter::executeReadRegister
            );
        case K::WriteRegister:
            return dispatch(
                dynamic_cast<const ir::IRWriteRegisterInstruction*>(&instruction),
                &IRInterpreter::executeWriteRegister
            );
        case K::Logic:
            return dispatch(
                dynamic_cast<const ir::IRLogicInstruction*>(&instruction),
                &IRInterpreter::executeLogic
            );
        case K::Shift:
            return dispatch(
                dynamic_cast<const ir::IRShiftInstruction*>(&instruction),
                &IRInterpreter::executeShift
            );
        case K::Compare:
            return dispatch(
                dynamic_cast<const ir::IRCompareInstruction*>(&instruction),
                &IRInterpreter::executeCompare
            );
        case K::Branch:
            return dispatch(
                dynamic_cast<const ir::IRBranchInstruction*>(&instruction),
                &IRInterpreter::executeBranch
            );
        case K::Jump:
            return dispatch(
                dynamic_cast<const ir::IRJumpInstruction*>(&instruction),
                &IRInterpreter::executeJump
            );
        case K::Load:
            return dispatch(
                dynamic_cast<const ir::IRLoadInstruction*>(&instruction),
                &IRInterpreter::executeLoad
            );
        case K::Store:
            return dispatch(
                dynamic_cast<const ir::IRStoreInstruction*>(&instruction),
                &IRInterpreter::executeStore
            );
        case K::System:
            return dispatch(
                dynamic_cast<const ir::IRSystemInstruction*>(&instruction),
                &IRInterpreter::executeSystem
            );
        case K::BitManipulation:
            return dispatch(
                dynamic_cast<const ir::IRBitManipulationInstruction*>(&instruction),
                &IRInterpreter::executeBitManipulation
            );
        default:
            return std::unexpected(
                IRExecutionError{
                    .code = IRExecutionErrorCode::UnsupportedOperation
                }
            );
    }

}

IRInterpreter::ExecutionResult
IRInterpreter::executeArithmetic(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::ArithmeticOp;
    using ir::IRArithmeticInstruction;

    const auto& arithmetic =
        static_cast<const IRArithmeticInstruction&>(instruction);

    const auto sources     = arithmetic.getSources();
    const auto destination = arithmetic.getDestination();

    if (sources.size() != 2 || !destination.has_value()) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const unsigned bits = getTypeBitWidth(destination->type);

    if (bits == 0) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const auto getOperandWidth = [](const ir::IROperand& operand) {
        return std::visit(
            [](const auto& value) {
                return getTypeBitWidth(value.type);
            },
            operand
        );
    };

    if (getOperandWidth(sources[0]) != bits ||
        getOperandWidth(sources[1]) != bits) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto lhsResult = resolveOperand(sources[0], context);

    if (!lhsResult) {
        return std::unexpected(toExecutionError(lhsResult.error()));
    }

    auto rhsResult = resolveOperand(sources[1], context);

    if (!rhsResult) {
        return std::unexpected(toExecutionError(rhsResult.error()));
    }

    const std::uint64_t mask = getTypeMask(destination->type);

    const std::uint64_t lhs =
        truncateToType(*lhsResult, destination->type);

    const std::uint64_t rhs =
        truncateToType(*rhsResult, destination->type);

    const std::uint64_t signBit =
        UINT64_C(1) << (bits - 1);

    std::uint64_t result = 0;

    const auto multiplyHighUnsigned = [](
        std::uint64_t a,
        std::uint64_t b,
        unsigned width
    ) -> std::uint64_t {

        if (width < 64) {
            return (a * b) >> width;
        }

        constexpr std::uint64_t limbMask = 0xFFFFFFFFULL;

        const std::uint64_t aLow  = a & limbMask;
        const std::uint64_t aHigh = a >> 32;

        const std::uint64_t bLow  = b & limbMask;
        const std::uint64_t bHigh = b >> 32;

        const std::uint64_t p0 = aLow * bLow;
        const std::uint64_t p1 = aLow * bHigh;
        const std::uint64_t p2 = aHigh * bLow;
        const std::uint64_t p3 = aHigh * bHigh;

        const std::uint64_t middle =
            (p0 >> 32) +
            (p1 & limbMask) +
            (p2 & limbMask);

        return p3 +
               (p1 >> 32) +
               (p2 >> 32) +
               (middle >> 32);
    };

    switch (arithmetic.getOperation()) {
        case ArithmeticOp::ADD:
            result = lhs + rhs;
            break;
        case ArithmeticOp::SUB:
            result = lhs - rhs;
            break;
        case ArithmeticOp::MUL:
            result = lhs * rhs;
            break;

        case ArithmeticOp::MUL_HIGH_UNSIGNED:
            result = multiplyHighUnsigned(lhs, rhs, bits);
            break;
        case ArithmeticOp::MUL_HIGH_SIGNED: {
            result = multiplyHighUnsigned(lhs, rhs, bits);

            if ((lhs & signBit) != 0) {
                result -= rhs;
            }

            if ((rhs & signBit) != 0) {
                result -= lhs;
            }

            break;
        }
        case ArithmeticOp::MUL_HIGH_SIGNED_UNSIGNED: {
            result = multiplyHighUnsigned(lhs, rhs, bits);

            if ((lhs & signBit) != 0) {
                result -= rhs;
            }

            break;
        }

        case ArithmeticOp::SDIV: {
            if (rhs == 0) {
                result = mask;
                break;
            }

            if (lhs == signBit && rhs == mask) {
                result = signBit;
                break;
            }

            const auto signedLhs =
                interpretSigned(lhs, destination->type);

            const auto signedRhs =
                interpretSigned(rhs, destination->type);

            result = static_cast<std::uint64_t>(
                signedLhs / signedRhs
            );

            break;
        }
        case ArithmeticOp::SREM: {
            if (rhs == 0) {
                result = lhs;
                break;
            }

            if (lhs == signBit && rhs == mask) {
                result = 0;
                break;
            }

            const auto signedLhs =
                interpretSigned(lhs, destination->type);

            const auto signedRhs =
                interpretSigned(rhs, destination->type);

            result = static_cast<std::uint64_t>(
                signedLhs % signedRhs
            );

            break;
        }
        case ArithmeticOp::UDIV:
            result = (rhs == 0)
                ? mask
                : lhs / rhs;
            break;
        case ArithmeticOp::UREM:
            result = (rhs == 0)
                ? lhs
                : lhs % rhs;
            break;

        case ArithmeticOp::SMIN: {
            const auto signedLhs =
                interpretSigned(lhs, destination->type);

            const auto signedRhs =
                interpretSigned(rhs, destination->type);

            result = (signedLhs < signedRhs)
                ? lhs
                : rhs;

            break;
        }
        case ArithmeticOp::SMAX: {
            const auto signedLhs =
                interpretSigned(lhs, destination->type);

            const auto signedRhs =
                interpretSigned(rhs, destination->type);

            result = (signedLhs > signedRhs)
                ? lhs
                : rhs;

            break;
        }

        case ArithmeticOp::UMIN:
            result = (lhs < rhs) ? lhs : rhs;
            break;
        case ArithmeticOp::UMAX:
            result = (lhs > rhs) ? lhs : rhs;
            break;

        default:
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::UnsupportedOperation
            });
    }

    auto destinationResult = defineDestination(
        *destination,
        result & mask,
        context
    );

    if (!destinationResult) {
        return std::unexpected(
            toExecutionError(destinationResult.error())
        );
    }

    return IRExecutionResult {
        .status = IRExecutionStatus::Continue
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::executeBranch(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::CompareOp;
    using ir::IRBranchInstruction;

    const auto& branch =
        static_cast<const IRBranchInstruction&>(instruction);

    const auto sources = branch.getSources();
    const auto& params = branch.getParameters();

    if (sources.size() != 4) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto getOperandType = [](const ir::IROperand& operand) {
        return std::visit(
            [](const auto& value) {
                return value.type;
            },
            operand
        );
    };

    const auto lhsType = getOperandType(sources[0]);
    const auto rhsType = getOperandType(sources[1]);

    const unsigned lhsBits = getTypeBitWidth(lhsType);
    const unsigned rhsBits = getTypeBitWidth(rhsType);

    if (lhsBits == 0 || lhsBits != rhsBits) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const auto condition = params.condition;

    if (lhsType != rhsType &&
        condition != CompareOp::EQUAL &&
        condition != CompareOp::NOTEQUAL) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const unsigned takenTargetBits =
        getTypeBitWidth(getOperandType(params.takenTarget));

    const unsigned notTakenTargetBits =
        getTypeBitWidth(getOperandType(params.notTakenTarget));

    if ((takenTargetBits    != 32 && takenTargetBits    != 64) ||
        (notTakenTargetBits != 32 && notTakenTargetBits != 64) ||
        takenTargetBits != notTakenTargetBits) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto lhsResult = resolveOperand(sources[0], context);

    if (!lhsResult) {
        return std::unexpected(toExecutionError(lhsResult.error()));
    }

    auto rhsResult = resolveOperand(sources[1], context);

    if (!rhsResult) {
        return std::unexpected(toExecutionError(rhsResult.error()));
    }

    const std::uint64_t lhs =
        truncateToType(*lhsResult, lhsType);

    const std::uint64_t rhs =
        truncateToType(*rhsResult, rhsType);

    const bool isSigned =
        lhsType == ir::IRType::I8  ||
        lhsType == ir::IRType::I16 ||
        lhsType == ir::IRType::I32 ||
        lhsType == ir::IRType::I64;

    const std::int64_t signedLhs =
        interpretSigned(lhs, lhsType);

    const std::int64_t signedRhs =
        interpretSigned(rhs, rhsType);

    bool conditionMet = false;

    switch (condition) {
        case CompareOp::EQUAL:
            conditionMet = lhs == rhs;
            break;
        case CompareOp::NOTEQUAL:
            conditionMet = lhs != rhs;
            break;
        case CompareOp::LESS:
            conditionMet = isSigned
                ? signedLhs < signedRhs
                : lhs < rhs;
            break;
        case CompareOp::LESSEQUAL:
            conditionMet = isSigned
                ? signedLhs <= signedRhs
                : lhs <= rhs;
            break;
        case CompareOp::GREATER:
            conditionMet = isSigned
                ? signedLhs > signedRhs
                : lhs > rhs;
            break;
        case CompareOp::GREATEREQUAL:
            conditionMet = isSigned
                ? signedLhs >= signedRhs
                : lhs >= rhs;
            break;
        default:
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::UnsupportedOperation
            });
    }

    const auto& targetOperand = conditionMet
        ? params.takenTarget
        : params.notTakenTarget;

    const auto targetResult = resolveAddress(targetOperand, context);

    if (!targetResult) {
        return std::unexpected(toExecutionError(targetResult.error()));
    }

    const std::uint64_t target = *targetResult;

    if (target >= GuestMemory::addressSpaceSize) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidControlFlow
        });
    }

    if (target % rv32InstructionSize != 0) {
        return std::unexpected(IRExecutionError{
            .code = conditionMet
                ? IRExecutionErrorCode::InstructionAddressMisaligned
                : IRExecutionErrorCode::InvalidControlFlow
        });
    }

    context.cpuState().setPC(target);

    return IRExecutionResult {
        .status = IRExecutionStatus::ControlTransfer
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::executeReadRegister(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::IRReadRegisterInstruction;

    const auto* read =
        dynamic_cast<const IRReadRegisterInstruction*>(&instruction);

    if (read == nullptr) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto source      = read->getSourceGuestRegister();
    const auto destination = read->getDestination();

    if (!destination.has_value()) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const unsigned sourceBits      = getTypeBitWidth(source.type);
    const unsigned destinationBits = getTypeBitWidth(destination->type);

    if ((sourceBits != 32 && sourceBits != 64) ||
        sourceBits != destinationBits) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto valueResult = readGuestRegister(source, context);

    if (!valueResult) {
        return std::unexpected(valueResult.error());
    }

    auto destinationResult = defineDestination(
        *destination,
        *valueResult,
        context
    );

    if (!destinationResult) {
        return std::unexpected(
            toExecutionError(destinationResult.error())
        );
    }

    return IRExecutionResult{
        .status = IRExecutionStatus::Continue
    };
}


IRInterpreter::ExecutionResult
IRInterpreter::executeWriteRegister(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::IRWriteRegisterInstruction;

    const auto* write =
        dynamic_cast<const IRWriteRegisterInstruction*>(&instruction);

    if (write == nullptr) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto destination = write->getDestinationGuestRegister();
    const auto sources     = write->getSources();

    if (sources.size() != 1) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto* source =
        std::get_if<ir::IRValue>(&sources.front());

    if (source == nullptr) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperand
        });
    }

    const unsigned sourceBits      = getTypeBitWidth(source->type);
    const unsigned destinationBits = getTypeBitWidth(destination.type);

    if ((destinationBits != 32 && destinationBits != 64) ||
        destinationBits != sourceBits) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto valueResult = resolveOperand(
        sources.front(),
        context
    );

    if (!valueResult) {
        return std::unexpected(
            toExecutionError(valueResult.error())
        );
    }

    auto writeResult = writeGuestRegister(
        destination,
        *valueResult,
        context
    );

    if (!writeResult) {
        return std::unexpected(writeResult.error());
    }

    return IRExecutionResult{
        .status = IRExecutionStatus::Continue
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::executeLogic(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::LogicOp;
    using ir::IRLogicInstruction;

    const auto& logical =
        static_cast<const IRLogicInstruction&>(instruction);

    const auto sources     = logical.getSources();
    const auto destination = logical.getDestination();

    if (sources.size() != 2 || !destination) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const unsigned bits = getTypeBitWidth(destination->type);

    if (bits == 0 ||
        getTypeBitWidth(std::visit(
            [](const auto& value) { return value.type; },
            sources[0]
        )) != bits ||
        getTypeBitWidth(std::visit(
            [](const auto& value) { return value.type; },
            sources[1]
        )) != bits) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const auto lhsResult = resolveOperand(sources[0], context);
    if (!lhsResult) {
        return std::unexpected(toExecutionError(lhsResult.error()));
    }

    const auto rhsResult = resolveOperand(sources[1], context);
    if (!rhsResult) {
        return std::unexpected(toExecutionError(rhsResult.error()));
    }

    const auto lhs = truncateToType(*lhsResult, destination->type);
    const auto rhs = truncateToType(*rhsResult, destination->type);

    std::uint64_t result = 0;

    switch (logical.getOperation()) {
        case LogicOp::AND:
            result = lhs & rhs;
            break;
        case LogicOp::OR:
            result = lhs | rhs;
            break;
        case LogicOp::XOR:
            result = lhs ^ rhs;
            break;
        case LogicOp::AND_NOT:
            result = lhs & ~rhs;
            break;
        case LogicOp::OR_NOT:
            result = lhs | ~rhs;
            break;
        case LogicOp::XNOR:
            result = ~(lhs ^ rhs);
            break;
        default:
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::UnsupportedOperation
            });
    }

    auto destinationResult = defineDestination(
        *destination,
        result,
        context
    );

    if (!destinationResult) {
        return std::unexpected(
            toExecutionError(destinationResult.error())
        );
    }

    return IRExecutionResult{
        .status = IRExecutionStatus::Continue
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::executeShift(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::IRShiftInstruction;

    const auto& shift =
        static_cast<const IRShiftInstruction&>(instruction);

    const auto params      = shift.getParameters();
    const auto sources     = shift.getSources();
    const auto destination = shift.getDestination();

    if (sources.size() != 2 || !destination) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto operandBitWidth = [](const IROperand& operand) {
        return std::visit(
            [](const auto& value) { return getTypeBitWidth(value.type); },
            operand
        );
    };
    const unsigned bits = getTypeBitWidth(destination->type);

    if (bits == 0 || operandBitWidth(sources[0]) != bits ||
        operandBitWidth(sources[1]) == 0) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const bool shiftLeft = params.direction == ShiftDirection::LEFT;
    if (!shiftLeft && params.direction != ShiftDirection::RIGHT) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::UnsupportedOperation
        });
    }

    const auto lhsResult = resolveOperand(sources[0], context);
    if (!lhsResult) {
        return std::unexpected(toExecutionError(lhsResult.error()));
    }

    const auto rhsResult = resolveOperand(sources[1], context);
    if (!rhsResult) {
        return std::unexpected(toExecutionError(rhsResult.error()));
    }

    const std::uint64_t mask = getTypeMask(destination->type);

    const std::uint64_t lhs =
        truncateToType(*lhsResult, destination->type);

    const unsigned amount =
        static_cast<unsigned>(*rhsResult % bits);

    const std::uint64_t signBit =
        UINT64_C(1) << (bits - 1);

    std::uint64_t result = 0;

    switch (params.type) {
        case ShiftType::LOGICAL:
        case ShiftType::ARITHMETIC: {
            if (shiftLeft) {
                result = lhs << amount;
            }
            else {
                result = lhs >> amount;

                if (params.type == ShiftType::ARITHMETIC &&
                    (lhs & signBit) != 0 && amount != 0) {
                    result |= mask ^ (mask >> amount);
                }
            }

            break;
        }
        case ShiftType::ROTATE: {
            if (amount == 0) {
                result = lhs;
                break;
            }

            if (shiftLeft) {
                result =
                    (lhs << amount) |
                    (lhs >> (bits - amount));
            }
            else {
                result =
                    (lhs >> amount) |
                    (lhs << (bits - amount));
            }

            break;
        }
        default:
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::UnsupportedOperation
            });
    }

    auto destinationResult = defineDestination(
        *destination,
        result & mask,
        context
    );

    if (!destinationResult) {
        return std::unexpected(
            toExecutionError(destinationResult.error())
        );
    }

    return IRExecutionResult{
        .status = IRExecutionStatus::Continue
    };
}


IRInterpreter::ExecutionResult
IRInterpreter::executeCompare(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::CompareOp;
    using ir::IRCompareInstruction;

    const auto& compare =
        static_cast<const IRCompareInstruction&>(instruction);

    const auto sources     = compare.getSources();
    const auto destination = compare.getDestination();

    if (sources.size() != 2 || !destination) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto lhsType = std::visit(
        [](const auto& value) { return value.type; },
        sources[0]
    );

    const auto rhsType = std::visit(
        [](const auto& value) { return value.type; },
        sources[1]
    );

    const unsigned bits = getTypeBitWidth(lhsType);

    const unsigned destinationBits =
        getTypeBitWidth(destination->type);

    const bool equalityComparison =
        compare.getOperation() == CompareOp::EQUAL ||
        compare.getOperation() == CompareOp::NOTEQUAL;

    if ((bits != 32 && bits != 64) ||
        getTypeBitWidth(rhsType) != bits ||
        destinationBits == 0 ||
        (!equalityComparison && lhsType != rhsType)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const auto lhsResult = resolveOperand(sources[0], context);
    if (!lhsResult) {
        return std::unexpected(toExecutionError(lhsResult.error()));
    }

    const auto rhsResult = resolveOperand(sources[1], context);
    if (!rhsResult) {
        return std::unexpected(toExecutionError(rhsResult.error()));
    }

    const std::uint64_t lhs =
        truncateToType(*lhsResult, lhsType);

    const std::uint64_t rhs =
        truncateToType(*rhsResult, rhsType);

    const bool isSigned =
        lhsType == ir::IRType::I32 ||
        lhsType == ir::IRType::I64;

    bool result = false;

    switch (compare.getOperation()) {
        case CompareOp::EQUAL:
            result = lhs == rhs;
            break;
        case CompareOp::NOTEQUAL:
            result = lhs != rhs;
            break;
        case CompareOp::LESS:
            result = isSigned
                ? interpretSigned(lhs, lhsType) <
                  interpretSigned(rhs, rhsType)
                : lhs < rhs;
            break;
        case CompareOp::LESSEQUAL:
            result = isSigned
                ? interpretSigned(lhs, lhsType) <=
                  interpretSigned(rhs, rhsType)
                : lhs <= rhs;
            break;
        case CompareOp::GREATER:
            result = isSigned
                ? interpretSigned(lhs, lhsType) >
                  interpretSigned(rhs, rhsType)
                : lhs > rhs;
            break;
        case CompareOp::GREATEREQUAL:
            result = isSigned
                ? interpretSigned(lhs, lhsType) >=
                  interpretSigned(rhs, rhsType)
                : lhs >= rhs;
            break;
        default:
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::UnsupportedOperation
            });
    }

    auto destinationResult = defineDestination(
        *destination,
        static_cast<std::uint64_t>(result),
        context
    );

    if (!destinationResult) {
        return std::unexpected(
            toExecutionError(destinationResult.error())
        );
    }

    return IRExecutionResult{
        .status = IRExecutionStatus::Continue
    };
}


IRInterpreter::ExecutionResult
IRInterpreter::executeBitManipulation(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::BitManipulationOp;
    using ir::IRBitManipulationInstruction;

    const auto& bitManipulation =
        static_cast<const IRBitManipulationInstruction&>(instruction);

    const auto sources     = bitManipulation.getSources();
    const auto destination = bitManipulation.getDestination();

    if (sources.size() != 1 || !destination) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const unsigned bits = getTypeBitWidth(destination->type);

    if ((bits != 32 && bits != 64) ||
        getTypeBitWidth(std::visit(
            [](const auto& value) { return value.type; },
            sources.front()
        )) != bits) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const auto sourceResult = resolveOperand(
        sources.front(),
        context
    );

    if (!sourceResult) {
        return std::unexpected(toExecutionError(sourceResult.error()));
    }

    const std::uint64_t value =
        truncateToType(*sourceResult, destination->type);

    const std::uint64_t mask =
        getTypeMask(destination->type);

    std::uint64_t result = 0;

    switch (bitManipulation.getOperation()) {
        case BitManipulationOp::COUNT_LEADING_ZEROS:
            result = bits == 32
                ? std::countl_zero(static_cast<std::uint32_t>(value))
                : std::countl_zero(value);
            break;
         case BitManipulationOp::COUNT_TRAILING_ZEROS:
            result = bits == 32
                ? std::countr_zero(static_cast<std::uint32_t>(value))
                : std::countr_zero(value);
            break;
        case BitManipulationOp::POPULATION_COUNT:
            result = bits == 32
                ? std::popcount(static_cast<std::uint32_t>(value))
                : std::popcount(value);
            break;
        case BitManipulationOp::SIGN_EXTEND_BYTE: {
            const std::uint64_t byte = value & 0xFF;
            result = (byte & 0x80)
                ? byte | (mask & ~UINT64_C(0xFF))
                : byte;
            break;
        }
        case BitManipulationOp::SIGN_EXTEND_HALFWORD: {
            const std::uint64_t halfword = value & 0xFFFF;
            result = (halfword & 0x8000)
                ? halfword | (mask & ~UINT64_C(0xFFFF))
                : halfword;
            break;
        }
        case BitManipulationOp::ZERO_EXTEND_HALFWORD:
            result = value & UINT64_C(0xFFFF);
            break;
        case BitManipulationOp::OR_COMBINE_BYTES:
            for (unsigned shift = 0; shift < bits; shift += 8) {
                const std::uint64_t byte =
                    (value >> shift) & 0xFF;

                if (byte != 0) {
                    result |= UINT64_C(0xFF) << shift;
                }
            }
            break;
        case BitManipulationOp::REVERSE_BYTES: {
            const unsigned byteCount = bits / 8;

            for (unsigned i = 0; i < byteCount; ++i) {
                const std::uint64_t byte =
                    (value >> (i * 8)) & 0xFF;

                result |= byte <<
                    ((byteCount - 1 - i) * 8);
            }

            break;
        }
        default:
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::UnsupportedOperation
            });
    }

    auto destinationResult = defineDestination(
        *destination,
        result & mask,
        context
    );

    if (!destinationResult) {
        return std::unexpected(
            toExecutionError(destinationResult.error())
        );
    }

    return IRExecutionResult{
        .status = IRExecutionStatus::Continue
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::executeLoad(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::LoadExtension;
    using ir::IRLoadInstruction;

    const auto& load =
        static_cast<const IRLoadInstruction&>(instruction);

    const auto params      = load.getParameters();
    const auto sources     = load.getSources();
    const auto destination = load.getDestination();

    if (sources.size() != 1 || !destination.has_value()) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const unsigned accessBits =
        getTypeBitWidth(params.accessType);

    const unsigned destinationBits =
        getTypeBitWidth(destination->type);

    const auto addressType = std::visit(
        [](const auto& operand) {
            return operand.type;
        },
        sources.front()
    );
    const unsigned addressBits = getTypeBitWidth(addressType);

    if (accessBits == 0 ||
        accessBits % 8 != 0 ||
        destinationBits < accessBits ||
        (addressBits != 32 && addressBits != 64)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if (params.extension != LoadExtension::NONE &&
        params.extension != LoadExtension::ZERO &&
        params.extension != LoadExtension::SIGN) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::UnsupportedOperation
        });
    }

    if (params.extension == LoadExtension::NONE &&
        destinationBits != accessBits) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto addressResult = resolveAddress(
        sources.front(),
        context
    );

    if (!addressResult) {
        return std::unexpected(
            toExecutionError(addressResult.error())
        );
    }

    const std::size_t accessSize = accessBits / 8;

    auto memoryResult = readMemory(
        *addressResult,
        accessSize,
        context
    );

    if (!memoryResult) {
        return std::unexpected(memoryResult.error());
    }

    const std::uint64_t value = params.extension == LoadExtension::SIGN
        ? static_cast<std::uint64_t>(interpretSigned(*memoryResult, params.accessType))
        : *memoryResult;

    auto destinationResult = defineDestination(
        *destination,
        value,
        context
    );

    if (!destinationResult) {
        return std::unexpected(
            toExecutionError(destinationResult.error())
        );
    }

    return IRExecutionResult{
        .status = IRExecutionStatus::Continue
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::executeStore(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::StoreExtension;
    using ir::IRStoreInstruction;

    const auto& store =
        static_cast<const IRStoreInstruction&>(instruction);

    const auto& params  = store.getParameters();
    const auto sources  = store.getSources();

    if (sources.size() != 2 || store.hasDestination()) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto valueType = std::visit(
        [](const auto& operand) {
            return operand.type;
        },
        sources[0]
    );

    const auto addressType = std::visit(
        [](const auto& operand) {
            return operand.type;
        },
        sources[1]
    );

    const unsigned valueBits  = getTypeBitWidth(valueType);
    const unsigned accessBits = getTypeBitWidth(params.accessType);
    const unsigned addressBits = getTypeBitWidth(addressType);

    if (accessBits == 0 ||
        accessBits % 8 != 0 ||
        valueBits == 0 ||
        (addressBits != 32 && addressBits != 64)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto valueResult = resolveOperand(
        sources[0],
        context
    );

    if (!valueResult) {
        return std::unexpected(
            toExecutionError(valueResult.error())
        );
    }

    std::uint64_t value =
        truncateToType(*valueResult, valueType);

    switch (params.extension) {
        case StoreExtension::NONE:
            if (valueBits < accessBits) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperandType
                });
            }
            break;
        case StoreExtension::ZERO:
            break;
        case StoreExtension::SIGN:
            value = static_cast<std::uint64_t>(
                interpretSigned(value, valueType)
            );
            break;
        default:
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::UnsupportedOperation
            });
    }

    value = truncateToType(
        value,
        params.accessType
    );

    auto addressResult = resolveAddress(
        sources[1],
        context
    );

    if (!addressResult) {
        return std::unexpected(
            toExecutionError(addressResult.error())
        );
    }

    const std::size_t accessSize = accessBits / 8;

    auto memoryResult = writeMemory(
        *addressResult,
        value,
        accessSize,
        context
    );

    if (!memoryResult) {
        return std::unexpected(memoryResult.error());
    }

    return IRExecutionResult{
        .status = IRExecutionStatus::Continue
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::executeJump(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::IRJumpInstruction;

    const auto& jump =
        static_cast<const IRJumpInstruction&>(instruction);

    const auto sources      = jump.getSources();
    const auto linkRegister = jump.getLinkRegister();

    if (sources.size() != (linkRegister ? 2u : 1u) || jump.hasDestination()) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto targetType = std::visit(
        [](const auto& operand) {
            return operand.type;
        },
        sources.front()
    );

    const unsigned targetBits = getTypeBitWidth(targetType);
    if (targetBits != 32 && targetBits != 64) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    auto targetResult = resolveAddress(
        sources.front(),
        context
    );

    if (!targetResult) {
        return std::unexpected(
            toExecutionError(targetResult.error())
        );
    }

    const std::uint64_t target = *targetResult;

    if (target >= GuestMemory::addressSpaceSize) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidControlFlow
        });
    }

    if (target % rv32InstructionSize != 0) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InstructionAddressMisaligned
        });
    }

    if (linkRegister) {
        const auto* link = std::get_if<IRValue>(&sources[1]);
        if (!link || getTypeBitWidth(link->type) != getTypeBitWidth(linkRegister->type)) {
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::InvalidOperandType
            });
        }

        const auto returnAddress = context.getValue(*link);
        if (!returnAddress) {
            return std::unexpected(toExecutionError(returnAddress.error()));
        }

        if (*returnAddress >= GuestMemory::addressSpaceSize) {
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::InvalidControlFlow
            });
        }

        const auto linkResult = writeGuestRegister(
            *linkRegister,
            *returnAddress,
            context
        );

        if (!linkResult) {
            return std::unexpected(linkResult.error());
        }
    }

    context.cpuState().setPC(target);

    return IRExecutionResult{
        .status = IRExecutionStatus::ControlTransfer
    };
}


IRInterpreter::ExecutionResult
IRInterpreter::executeSystem(
    const ir::IRInstruction& instruction,
    IRExecutionContext&      context
) const {
    using ir::SystemOp;
    using ir::IRSystemInstruction;

    if (instruction.kind() != ir::IRKind::System) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto& system =
        static_cast<const IRSystemInstruction&>(instruction);

    const auto sources     = system.getSources();
    const auto destination = system.getDestination();

    switch (system.getOperation()) {
        case SystemOp::LOAD_IMMEDIATE: {
            if (sources.size() != 1 || !destination.has_value()) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidInstruction
                });
            }

            const auto* immediate =
                std::get_if<ir::IRImmediate>(&sources.front());

            if (immediate == nullptr) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperand
                });
            }

            if (immediate->type != destination->type ||
                getTypeBitWidth(immediate->type) == 0) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperandType
                });
            }

            auto destinationResult = defineDestination(
                *destination,
                immediate->value,
                context
            );

            if (!destinationResult) {
                return std::unexpected(
                    toExecutionError(destinationResult.error())
                );
            }

            return IRExecutionResult{
                .status = IRExecutionStatus::Continue
            };
        }

        case SystemOp::ENVIRONMENT_CALL: {
            if (sources.size() != 2 || destination.has_value()) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidInstruction
                });
            }

            const auto* instructionPC =
                std::get_if<ir::IRImmediate>(&sources[0]);

            const auto* resumePC =
                std::get_if<ir::IRImmediate>(&sources[1]);

            if (instructionPC == nullptr ||
                resumePC == nullptr) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperand
                });
            }

            const auto pcBits = getTypeBitWidth(instructionPC->type);
            if ((pcBits != 32 && pcBits != 64) ||
                getTypeBitWidth(resumePC->type) != pcBits) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperandType
                });
            }

            const auto currentPC = instructionPC->value;
            const auto nextPC = resumePC->value;

            if (currentPC >= GuestMemory::addressSpaceSize ||
                nextPC >= GuestMemory::addressSpaceSize ||
                currentPC % rv32InstructionSize != 0 ||
                nextPC != (currentPC + rv32InstructionSize) % GuestMemory::addressSpaceSize) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidControlFlow
                });
            }

            context.cpuState().setPC(currentPC);

            return IRExecutionResult{
                .status = IRExecutionStatus::SystemEvent
            };
        }

        default:
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::UnsupportedOperation
            });
    }
}

}
}
