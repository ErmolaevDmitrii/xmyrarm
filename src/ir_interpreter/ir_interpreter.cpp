#include "interpreter/ir_interpreter.hpp"
#include "float32.hpp"

#include <array>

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
    return ir::isFloatType(type) ? 0 : ir::getIRTypeBitWidth(type);
}

[[nodiscard]]
std::uint64_t getTypeMask(IRType type) noexcept {
    const unsigned bits = ir::getIRTypeBitWidth(type);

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

bool isValidRegisterTransfer(IRGuestRegister reg, IRType valueType) noexcept {
    if (!reg.hasValidType()) {
        return false;
    }
    if (reg.registerClass == ir::IRRegisterClass::FLOATING_POINT) {
        return valueType == reg.type;
    }

    const auto width = getTypeBitWidth(reg.type);
    return (width == 32 || width == 64) && width == getTypeBitWidth(valueType);
}

IRInterpreter::OperationResult checkFloatRegister(const CPUState& cpu, GuestRegisterId index) {
    const auto count = cpu.getFloatRegisterCount();
    if (count == 0) {
        return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::UnsupportedOperation});
    }
    if (index >= count) {
        return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::InvalidGuestRegister});
    }
    return {};
}

[[nodiscard]]
IRInterpreter::OperandResult readGuestRegister(
    const IRGuestRegister&    reg,
    const IRExecutionContext& context
) {
    const auto& cpu = context.cpuState();

    if (reg.registerClass == ir::IRRegisterClass::FLOATING_POINT) {
        if (const auto supported = checkFloatRegister(cpu, reg.id); !supported) {
            return std::unexpected(supported.error());
        }
        const auto bits = cpu.readFloatRegister(reg.id);
        if (!bits) {
            return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::GuestRegisterReadFailed});
        }
        return *bits;
    }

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

    if (reg.registerClass == ir::IRRegisterClass::FLOATING_POINT) {
        if (const auto supported = checkFloatRegister(cpu, reg.id); !supported) {
            return std::unexpected(supported.error());
        }
        if (cpu.writeFloatRegister(reg.id, static_cast<std::uint32_t>(value)) != CPUState::WriteRegisterResult::OK) {
            return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::GuestRegisterWriteFailed});
        }
        return {};
    }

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

namespace {

IRInterpreter::OperationResult validateBlock(const IRBasicBlock& block, std::uint64_t guestPC) {
    const auto guestBlockSize = block.getGuestBlockSize();

    if (guestBlockSize == 0) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    if (guestPC != block.getGuestBlockStartPC()   ||
        guestPC >= GuestMemory::addressSpaceSize  ||
        guestPC % rv32InstructionSize != 0        ||
        guestBlockSize % rv32InstructionSize != 0 ||
        guestBlockSize > GuestMemory::addressSpaceSize - guestPC) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidControlFlow
        });
    }

    return {};
}

bool validInstructionPC(
    const IRBasicBlock& block,
    std::uint64_t       pc,
    std::uint64_t       endPC
) {
    return pc >= block.getGuestBlockStartPC() && pc < endPC &&
           pc % rv32InstructionSize == 0;
}

constexpr
IRExecutionResult
continueExecution {
    .status = IRExecutionStatus::Continue
};

template<typename Op>
IRInterpreter::ExecutionResult validateOperation(Op op, Op first, Op last) {
    if (op < first || op > last) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::UnsupportedOperation
        });
    }
    return continueExecution;
}

}

PreparedIRBlock
IRInterpreter::prepare(IRBasicBlock block) const {
    PreparedIRBlock prepared(std::move(block));
    const auto& irBlock = prepared.block_;
    if (!validateBlock(irBlock, irBlock.getGuestBlockStartPC())) {
        return prepared;
    }

    const auto instructions = irBlock.getInstructions();
    const auto endPC = irBlock.getGuestBlockEndPC();
    std::vector<PreparedIRBlock::Entry> entries;
    entries.reserve(instructions.size());
    for (std::size_t index = 0; index < instructions.size(); ++index) {
        const auto& instruction = instructions[index];
        if (!instruction || !validInstructionPC(irBlock, instruction->getGuestPC(), endPC)) {
            return prepared;
        }

        const auto handlers = getHandlers(*instruction);
        if (!handlers || (instruction->isTerminator() && index + 1 != instructions.size()) ||
            !(this->*handlers->validate)(*instruction, nullptr)) {
            return prepared;
        }
        entries.push_back({instruction.get(), handlers->prepared, instruction->getGuestPC()});
    }
    prepared.entries_.emplace(std::move(entries));
    return prepared;
}

IRInterpreter::ExecutionResult
IRInterpreter::execute(
    const PreparedIRBlock& block,
    IRExecutionContext&    context
) const {
    if (!block.entries_) {
        return execute(block.block_, context);
    }
    if (context.cpuState().getPC() != block.block_.getGuestBlockStartPC()) {
        return std::unexpected(
            IRExecutionError{
                .code = IRExecutionErrorCode::InvalidControlFlow
            }
        );
    }

    context.beginBlock(block.entries_->size());
    for (const auto& entry : *block.entries_) {
        context.cpuState().setPC(entry.guestPC);
        auto result = (this->*entry.handler)(*entry.instruction, &context);
        if (!result || result->status != IRExecutionStatus::Continue) {
            return result;
        }
    }

    context.cpuState().setPC(
        static_cast<std::uint32_t>(
            block.block_.getGuestBlockEndPC()
        )
    );

    return IRExecutionResult{
        .status = IRExecutionStatus::BlockCompleted
    };
}

IRInterpreter::ExecutionResult
IRInterpreter::execute(const IRBasicBlock& block, IRExecutionContext& context) const {
    if (auto result = validateBlock(block, context.cpuState().getPC()); !result) {
        return std::unexpected(result.error());
    }

    context.beginBlock(block.getInstructionsCount());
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
        if (!validInstructionPC(block, instructionPC, blockEndPC)) {
            return std::unexpected(IRExecutionError{
                .code = IRExecutionErrorCode::InvalidControlFlow
            });
        }

        context.cpuState().setPC(instructionPC);

        const auto handlers = getHandlers(*instruction);
        if (!handlers) {
            return std::unexpected(
                IRExecutionError{
                    .code = handlers.error()
                }
            );
        }

        auto result = (this->*handlers->checked)(*instruction, &context);
        if (!result) {
            return std::unexpected(
                std::move(result.error())
            );
        }

        if (result->status != IRExecutionStatus::Continue) {
            if (index + 1 < instructions.size()) {
                return std::unexpected(
                    IRExecutionError{
                        .code =
                        IRExecutionErrorCode::InvalidControlFlow
                    }
                );
            }

            return *result;
        }

        if (instruction->isTerminator()) {
            return std::unexpected(
                IRExecutionError{
                    .code =
                    IRExecutionErrorCode::InvalidControlFlow
                }
            );
        }
    }

    context.cpuState().setPC(
        static_cast<std::uint32_t>(blockEndPC)
    );

    return IRExecutionResult{
        .status = IRExecutionStatus::BlockCompleted
    };
}

std::expected<
    IRInterpreter::InstructionHandlers,
    IRExecutionErrorCode
>
IRInterpreter::getHandlers(const IRInstruction& instruction) {
    using K = ir::IRKind;
    using M = ExecutionMode;
    const auto checkedType = [](const IRInstruction* typed, InstructionHandlers handlers)
        -> std::expected<InstructionHandlers, IRExecutionErrorCode> {
        if (typed != nullptr) {
            return handlers;
        }
        return std::unexpected(IRExecutionErrorCode::InvalidInstruction);
    };
    const auto floatHandlers = [&instruction, &checkedType]<typename T>() {
        return checkedType(dynamic_cast<const T*>(&instruction), {
            &IRInterpreter::executeFloat<M::Checked, T>,
            &IRInterpreter::executeFloat<M::Validate, T>,
            &IRInterpreter::executeFloat<M::Prepared, T>
        });
    };

    switch (instruction.kind()) {
        case K::Arithmetic:
            return checkedType(dynamic_cast<const ir::IRArithmeticInstruction*>(&instruction), {
                &IRInterpreter::executeArithmetic<M::Checked>,
                &IRInterpreter::executeArithmetic<M::Validate>,
                &IRInterpreter::executeArithmetic<M::Prepared>
            });
        case K::ReadRegister:
            return checkedType(dynamic_cast<const ir::IRReadRegisterInstruction*>(&instruction), {
                &IRInterpreter::executeReadRegister<M::Checked>,
                &IRInterpreter::executeReadRegister<M::Validate>,
                &IRInterpreter::executeReadRegister<M::Prepared>
            });
        case K::WriteRegister:
            return checkedType(dynamic_cast<const ir::IRWriteRegisterInstruction*>(&instruction), {
                &IRInterpreter::executeWriteRegister<M::Checked>,
                &IRInterpreter::executeWriteRegister<M::Validate>,
                &IRInterpreter::executeWriteRegister<M::Prepared>
            });
        case K::Logic:
            return checkedType(dynamic_cast<const ir::IRLogicInstruction*>(&instruction), {
                &IRInterpreter::executeLogic<M::Checked>,
                &IRInterpreter::executeLogic<M::Validate>,
                &IRInterpreter::executeLogic<M::Prepared>
            });
        case K::Shift:
            return checkedType(dynamic_cast<const ir::IRShiftInstruction*>(&instruction), {
                &IRInterpreter::executeShift<M::Checked>,
                &IRInterpreter::executeShift<M::Validate>,
                &IRInterpreter::executeShift<M::Prepared>
            });
        case K::Compare:
            return checkedType(dynamic_cast<const ir::IRCompareInstruction*>(&instruction), {
                &IRInterpreter::executeCompare<M::Checked>,
                &IRInterpreter::executeCompare<M::Validate>,
                &IRInterpreter::executeCompare<M::Prepared>
            });
        case K::Branch:
            return checkedType(dynamic_cast<const ir::IRBranchInstruction*>(&instruction), {
                &IRInterpreter::executeBranch<M::Checked>,
                &IRInterpreter::executeBranch<M::Validate>,
                &IRInterpreter::executeBranch<M::Prepared>
            });
        case K::Jump:
            return checkedType(dynamic_cast<const ir::IRJumpInstruction*>(&instruction), {
                &IRInterpreter::executeJump<M::Checked>,
                &IRInterpreter::executeJump<M::Validate>,
                &IRInterpreter::executeJump<M::Prepared>
            });
        case K::Load:
            return checkedType(dynamic_cast<const ir::IRLoadInstruction*>(&instruction), {
                &IRInterpreter::executeLoad<M::Checked>,
                &IRInterpreter::executeLoad<M::Validate>,
                &IRInterpreter::executeLoad<M::Prepared>
            });
        case K::Store:
            return checkedType(dynamic_cast<const ir::IRStoreInstruction*>(&instruction), {
                &IRInterpreter::executeStore<M::Checked>,
                &IRInterpreter::executeStore<M::Validate>,
                &IRInterpreter::executeStore<M::Prepared>
            });
        case K::System:
            return checkedType(dynamic_cast<const ir::IRSystemInstruction*>(&instruction), {
                &IRInterpreter::executeSystem<M::Checked>,
                &IRInterpreter::executeSystem<M::Validate>,
                &IRInterpreter::executeSystem<M::Prepared>
            });
        case K::BitManipulation:
            return checkedType(dynamic_cast<const ir::IRBitManipulationInstruction*>(&instruction), {
                &IRInterpreter::executeBitManipulation<M::Checked>,
                &IRInterpreter::executeBitManipulation<M::Validate>,
                &IRInterpreter::executeBitManipulation<M::Prepared>
            });
        case K::CsrAccess:
            return checkedType(dynamic_cast<const ir::IRCsrAccessInstruction*>(&instruction), {
                &IRInterpreter::executeCsrAccess<M::Checked>,
                &IRInterpreter::executeCsrAccess<M::Validate>,
                &IRInterpreter::executeCsrAccess<M::Prepared>
            });
        case K::FloatArithmetic:
            return floatHandlers.operator()<ir::IRFloatArithmeticInstruction>();
        case K::FloatFused:
            return floatHandlers.operator()<ir::IRFloatFusedInstruction>();
        case K::FloatSign:
            return floatHandlers.operator()<ir::IRFloatSignInstruction>();
        case K::FloatMinMax:
            return floatHandlers.operator()<ir::IRFloatMinMaxInstruction>();
        case K::FloatCompare:
            return floatHandlers.operator()<ir::IRFloatCompareInstruction>();
        case K::FloatConvert:
            return floatHandlers.operator()<ir::IRFloatConvertInstruction>();
        case K::FloatClassify:
            return floatHandlers.operator()<ir::IRFloatClassifyInstruction>();
        case K::Bitcast:
            return checkedType(dynamic_cast<const ir::IRBitcastInstruction*>(&instruction), {
                &IRInterpreter::executeBitcast<M::Checked>,
                &IRInterpreter::executeBitcast<M::Validate>,
                &IRInterpreter::executeBitcast<M::Prepared>
            });
    }
    return std::unexpected(IRExecutionErrorCode::UnsupportedOperation);
}

namespace {

std::optional<ir::FloatRoundingMode> effectiveRounding(ir::FloatRoundingMode rounding, const CPUState& cpu) {
    using R = ir::FloatRoundingMode;
    if (rounding != R::DYNAMIC) {
        return rounding;
    }
    switch (cpu.readFloatRoundingMode()) {
        case 0: return R::NEAREST_EVEN;
        case 1: return R::TOWARD_ZERO;
        case 2: return R::TOWARD_NEGATIVE;
        case 3: return R::TOWARD_POSITIVE;
        case 4: return R::NEAREST_MAX_MAGNITUDE;
        default: return std::nullopt;
    }
}

template<typename Parameters>
float32::Result evaluateFloat(Parameters params, ir::FloatRoundingMode rounding,
                              const std::array<std::uint32_t, 3>& inputs) {
    const auto [a, b, c] = inputs;
    if constexpr (std::is_same_v<Parameters, ir::FloatArithmeticParameters>) {
        return float32::arithmetic(params.operation, rounding, a, b);
    } else if constexpr (std::is_same_v<Parameters, ir::FloatFusedParameters>) {
        return float32::fused(params.operation, rounding, a, b, c);
    } else if constexpr (std::is_same_v<Parameters, ir::FloatSignParameters>) {
        return float32::sign(params.operation, a, b);
    } else if constexpr (std::is_same_v<Parameters, ir::FloatMinMaxParameters>) {
        return float32::minMax(params.operation, a, b);
    } else if constexpr (std::is_same_v<Parameters, ir::FloatCompareParameters>) {
        return float32::compare(params.condition, params.signaling, a, b);
    } else if constexpr (std::is_same_v<Parameters, ir::FloatConvertParameters>) {
        return float32::convert(params, rounding, a);
    } else {
        static_assert(std::is_same_v<Parameters, ir::FloatClassifyParameters>);
        return float32::classify(a);
    }
}

}

template<IRInterpreter::ExecutionMode Mode, typename FloatInstruction>
IRInterpreter::ExecutionResult
IRInterpreter::executeFloat(const ir::IRInstruction& instruction, IRExecutionContext* executionContext) const {
    const auto& operation = static_cast<const FloatInstruction&>(instruction);
    if constexpr (Mode != ExecutionMode::Prepared) {
        if (!operation.isValid()) {
            return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::InvalidInstruction});
        }
    }
    if constexpr (Mode == ExecutionMode::Validate) {
        return continueExecution;
    }

    auto& context = *executionContext;
    auto& cpu = context.cpuState();
    if (cpu.getFloatRegisterCount() == 0) {
        return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::UnsupportedOperation});
    }

    std::array<std::uint32_t, 3> inputs{};
    const auto sources = operation.getSources();
    for (std::size_t index = 0; index < sources.size(); ++index) {
        const auto operand = resolveOperand(sources[index], context);
        if (!operand) {
            return std::unexpected(toExecutionError(operand.error()));
        }
        inputs[index] = static_cast<std::uint32_t>(*operand);
    }

    const auto params = operation.getParameters();
    auto rounding = ir::FloatRoundingMode::NEAREST_EVEN;
    if constexpr (requires { params.roundingMode; }) {
        const auto effective = effectiveRounding(params.roundingMode, cpu);
        if (!effective) {
            return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::InvalidInstruction});
        }
        rounding = *effective;
    }

    const auto result = evaluateFloat(params, rounding, inputs);
    const auto defined = defineDestination(*operation.getDestination(), result.bits, context);
    if (!defined) {
        return std::unexpected(toExecutionError(defined.error()));
    }
    if (result.flags != 0) {
        cpu.accumulateFloatFlags(result.flags);
    }
    return continueExecution;
}

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeBitcast(const ir::IRInstruction& instruction, IRExecutionContext* executionContext) const {
    const auto& bitcast = static_cast<const ir::IRBitcastInstruction&>(instruction);
    if constexpr (Mode != ExecutionMode::Prepared) {
        if (!bitcast.isValid()) {
            return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::InvalidInstruction});
        }
    }
    if constexpr (Mode == ExecutionMode::Validate) {
        return continueExecution;
    }

    auto& context = *executionContext;
    const auto bits = resolveOperand(bitcast.getSources().front(), context);
    if (!bits) {
        return std::unexpected(toExecutionError(bits.error()));
    }
    const auto defined = defineDestination(*bitcast.getDestination(), *bits, context);
    if (!defined) {
        return std::unexpected(toExecutionError(defined.error()));
    }
    return continueExecution;
}

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeArithmetic(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::ArithmeticOp;
    using ir::IRArithmeticInstruction;

    const auto& arithmetic =
        static_cast<const IRArithmeticInstruction&>(instruction);

    const auto sources     = arithmetic.getSources();
    const auto destination = arithmetic.getDestination();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 2 || !destination.has_value())) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const unsigned bits = getTypeBitWidth(destination->type);

    if (Mode != ExecutionMode::Prepared && (bits == 0)) {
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

    if (Mode != ExecutionMode::Prepared && (getOperandWidth(sources[0]) != bits ||
         getOperandWidth(sources[1]) != bits)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return validateOperation(
            arithmetic.getOperation(),
            ArithmeticOp::ADD,
            ArithmeticOp::UMAX
        );
    }

    auto& context = *executionContext;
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

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeBranch(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::CompareOp;
    using ir::IRBranchInstruction;

    const auto& branch =
        static_cast<const IRBranchInstruction&>(instruction);

    const auto sources = branch.getSources();
    const auto& params = branch.getParameters();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 4)) {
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

    if (Mode != ExecutionMode::Prepared && (lhsBits == 0 || lhsBits != rhsBits)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const auto condition = params.condition;

    if (Mode != ExecutionMode::Prepared && (lhsType != rhsType &&
         condition != CompareOp::EQUAL &&
         condition != CompareOp::NOTEQUAL)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const unsigned takenTargetBits =
        getTypeBitWidth(getOperandType(params.takenTarget));

    const unsigned notTakenTargetBits =
        getTypeBitWidth(getOperandType(params.notTakenTarget));

    if (Mode != ExecutionMode::Prepared && ((takenTargetBits    != 32 && takenTargetBits    != 64) ||
         (notTakenTargetBits != 32 && notTakenTargetBits != 64) ||
         takenTargetBits != notTakenTargetBits)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return validateOperation(condition, CompareOp::EQUAL, CompareOp::GREATEREQUAL);
    }

    auto& context = *executionContext;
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

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeReadRegister(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::IRReadRegisterInstruction;

    const auto& read = static_cast<const IRReadRegisterInstruction&>(instruction);

    const auto source      = read.getSourceGuestRegister();
    const auto destination = read.getDestination();

    if (Mode != ExecutionMode::Prepared && (!destination.has_value())) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    if (Mode != ExecutionMode::Prepared && !isValidRegisterTransfer(source, destination->type)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return continueExecution;
    }

    auto& context = *executionContext;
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


template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeWriteRegister(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::IRWriteRegisterInstruction;

    const auto& write = static_cast<const IRWriteRegisterInstruction&>(instruction);

    const auto destination = write.getDestinationGuestRegister();
    const auto sources     = write.getSources();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 1)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const auto* source =
        std::get_if<ir::IRValue>(&sources.front());

    if (Mode != ExecutionMode::Prepared && (source == nullptr)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperand
        });
    }

    if (Mode != ExecutionMode::Prepared && !isValidRegisterTransfer(destination, source->type)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return continueExecution;
    }

    auto& context = *executionContext;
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

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeLogic(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::LogicOp;
    using ir::IRLogicInstruction;

    const auto& logical =
        static_cast<const IRLogicInstruction&>(instruction);

    const auto sources     = logical.getSources();
    const auto destination = logical.getDestination();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 2 || !destination)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const unsigned bits = getTypeBitWidth(destination->type);

    const auto operandBits = [](const IROperand& operand) {
        return std::visit([](const auto& value) { return getTypeBitWidth(value.type); }, operand);
    };
    if (Mode != ExecutionMode::Prepared &&
        (bits == 0 || operandBits(sources[0]) != bits || operandBits(sources[1]) != bits)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return validateOperation(logical.getOperation(), LogicOp::AND, LogicOp::XNOR);
    }

    auto& context = *executionContext;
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

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeShift(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::ShiftDirection;
    using ir::ShiftType;
    using ir::IRShiftInstruction;

    const auto& shift =
        static_cast<const IRShiftInstruction&>(instruction);

    const auto params      = shift.getParameters();
    const auto sources     = shift.getSources();
    const auto destination = shift.getDestination();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 2 || !destination)) {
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

    if (Mode != ExecutionMode::Prepared && (bits == 0 || operandBitWidth(sources[0]) != bits ||
         operandBitWidth(sources[1]) == 0)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    const bool shiftLeft = params.direction == ShiftDirection::LEFT;
    if (Mode != ExecutionMode::Prepared && (!shiftLeft && params.direction != ShiftDirection::RIGHT)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::UnsupportedOperation
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return validateOperation(params.type, ShiftType::LOGICAL, ShiftType::ROTATE);
    }

    auto& context = *executionContext;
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


template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeCompare(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::CompareOp;
    using ir::IRCompareInstruction;

    const auto& compare =
        static_cast<const IRCompareInstruction&>(instruction);

    const auto sources     = compare.getSources();
    const auto destination = compare.getDestination();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 2 || !destination)) {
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

    if (Mode != ExecutionMode::Prepared && ((bits != 32 && bits != 64) ||
         getTypeBitWidth(rhsType) != bits ||
         destinationBits == 0 ||
         (!equalityComparison && lhsType != rhsType))) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return validateOperation(compare.getOperation(), CompareOp::EQUAL, CompareOp::GREATEREQUAL);
    }

    auto& context = *executionContext;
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


template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeBitManipulation(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::BitManipulationOp;
    using ir::IRBitManipulationInstruction;

    const auto& bitManipulation =
        static_cast<const IRBitManipulationInstruction&>(instruction);

    const auto sources     = bitManipulation.getSources();
    const auto destination = bitManipulation.getDestination();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 1 || !destination)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidInstruction
        });
    }

    const unsigned bits = getTypeBitWidth(destination->type);

    if (Mode != ExecutionMode::Prepared &&
        ((bits != 32 && bits != 64) ||
         std::visit([](const auto& value) { return getTypeBitWidth(value.type); },
                    sources.front()) != bits)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return validateOperation(bitManipulation.getOperation(),
                                 BitManipulationOp::COUNT_LEADING_ZEROS,
                                 BitManipulationOp::REVERSE_BYTES);
    }

    auto& context = *executionContext;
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

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeLoad(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::LoadExtension;
    using ir::IRLoadInstruction;

    const auto& load =
        static_cast<const IRLoadInstruction&>(instruction);

    const auto params      = load.getParameters();
    const auto sources     = load.getSources();
    const auto destination = load.getDestination();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 1 || !destination.has_value())) {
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

    if (Mode != ExecutionMode::Prepared && (accessBits == 0 ||
         accessBits % 8 != 0 ||
         destinationBits < accessBits ||
         (addressBits != 32 && addressBits != 64))) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if (Mode != ExecutionMode::Prepared && (params.extension != LoadExtension::NONE &&
         params.extension != LoadExtension::ZERO &&
         params.extension != LoadExtension::SIGN)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::UnsupportedOperation
        });
    }

    if (Mode != ExecutionMode::Prepared && (params.extension == LoadExtension::NONE &&
         destinationBits != accessBits)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        return continueExecution;
    }

    auto& context = *executionContext;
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

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeStore(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::StoreExtension;
    using ir::IRStoreInstruction;

    const auto& store =
        static_cast<const IRStoreInstruction&>(instruction);

    const auto& params  = store.getParameters();
    const auto sources  = store.getSources();

    if (Mode != ExecutionMode::Prepared && (sources.size() != 2 || store.hasDestination())) {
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

    if (Mode != ExecutionMode::Prepared && (accessBits == 0 ||
         accessBits % 8 != 0 ||
         valueBits == 0 ||
         (addressBits != 32 && addressBits != 64))) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        if (params.extension == StoreExtension::NONE && valueBits < accessBits) {
            return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::InvalidOperandType});
        }
        return validateOperation(params.extension, StoreExtension::NONE, StoreExtension::SIGN);
    }

    auto& context = *executionContext;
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
            if (Mode != ExecutionMode::Prepared && valueBits < accessBits) {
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

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeJump(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::IRJumpInstruction;

    const auto& jump =
        static_cast<const IRJumpInstruction&>(instruction);

    const auto sources      = jump.getSources();
    const auto linkRegister = jump.getLinkRegister();

    if (Mode != ExecutionMode::Prepared && (sources.size() != (linkRegister ? 2u : 1u) || jump.hasDestination())) {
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
    if (Mode != ExecutionMode::Prepared && (targetBits != 32 && targetBits != 64)) {
        return std::unexpected(IRExecutionError{
            .code = IRExecutionErrorCode::InvalidOperandType
        });
    }

    if constexpr (Mode == ExecutionMode::Validate) {
        if (linkRegister) {
            const auto* link = std::get_if<IRValue>(&sources[1]);
            if (!link || linkRegister->registerClass != ir::IRRegisterClass::GENERAL_PURPOSE ||
                !isValidRegisterTransfer(*linkRegister, link->type)) {
                return std::unexpected(IRExecutionError{.code = IRExecutionErrorCode::InvalidOperandType});
            }
        }
        return continueExecution;
    }

    auto& context = *executionContext;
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
        if (Mode != ExecutionMode::Prepared &&
            (!link || linkRegister->registerClass != ir::IRRegisterClass::GENERAL_PURPOSE ||
             !isValidRegisterTransfer(*linkRegister, link->type))) {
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


template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeSystem(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::SystemOp;
    using ir::IRSystemInstruction;

    const auto& system =
        static_cast<const IRSystemInstruction&>(instruction);

    const auto sources     = system.getSources();
    const auto destination = system.getDestination();

    switch (system.getOperation()) {
        case SystemOp::LOAD_IMMEDIATE: {
            if (Mode != ExecutionMode::Prepared && (sources.size() != 1 || !destination.has_value())) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidInstruction
                });
            }

            const auto* immediate =
                std::get_if<ir::IRImmediate>(&sources.front());

            if (Mode != ExecutionMode::Prepared && (immediate == nullptr)) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperand
                });
            }

            if (Mode != ExecutionMode::Prepared && (immediate->type != destination->type ||
                 getTypeBitWidth(immediate->type) == 0)) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperandType
                });
            }

            if constexpr (Mode == ExecutionMode::Validate) {
                return continueExecution;
            }

            auto destinationResult = defineDestination(
                *destination,
                immediate->value,
                *executionContext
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
            if (Mode != ExecutionMode::Prepared && (sources.size() != 2 || destination.has_value())) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidInstruction
                });
            }

            const auto* instructionPC =
                std::get_if<ir::IRImmediate>(&sources[0]);

            const auto* resumePC =
                std::get_if<ir::IRImmediate>(&sources[1]);

            if (Mode != ExecutionMode::Prepared && (instructionPC == nullptr ||
                 resumePC == nullptr)) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperand
                });
            }

            const auto pcBits = getTypeBitWidth(instructionPC->type);
            if (Mode != ExecutionMode::Prepared && ((pcBits != 32 && pcBits != 64) ||
                 getTypeBitWidth(resumePC->type) != pcBits)) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidOperandType
                });
            }

            const auto currentPC = instructionPC->value;
            const auto nextPC = resumePC->value;

            if (Mode != ExecutionMode::Prepared && (currentPC >= GuestMemory::addressSpaceSize ||
                 nextPC >= GuestMemory::addressSpaceSize ||
                 currentPC % rv32InstructionSize != 0 ||
                 nextPC != (currentPC + rv32InstructionSize) % GuestMemory::addressSpaceSize)) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::InvalidControlFlow
                });
            }

            if constexpr (Mode == ExecutionMode::Validate) {
                return continueExecution;
            }

            executionContext->cpuState().setPC(currentPC);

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

template<IRInterpreter::ExecutionMode Mode>
IRInterpreter::ExecutionResult
IRInterpreter::executeCsrAccess(
    const ir::IRInstruction& instruction,
    IRExecutionContext*      executionContext
) const {
    using ir::CsrOperation;
    using ir::IRCsrAccessInstruction;

    const auto& csrAccess =
        static_cast<const IRCsrAccessInstruction&>(instruction);

    const auto params = csrAccess.getParameters();

    switch (params.operation) {
        case CsrOperation::READ: {
            const auto destination = csrAccess.getDestination();

            if constexpr (Mode != ExecutionMode::Prepared) {
                if (!csrAccess.getSources().empty() || !destination) {
                    return std::unexpected(IRExecutionError{
                        .code = IRExecutionErrorCode::InvalidInstruction
                    });
                }

                if (destination->type != params.csr.type || getTypeBitWidth(destination->type) == 0) {
                    return std::unexpected(IRExecutionError{
                        .code = IRExecutionErrorCode::InvalidDestination
                    });
                }
            }

            if constexpr (Mode == ExecutionMode::Validate) {
                return continueExecution;
            }

            auto& context = *executionContext;
            const auto readResult = context.cpuState().readCsr(params.csr.address);

            if (!readResult) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::GuestCsrAccessFailed
                });
            }

            const auto destinationResult = defineDestination(
                *destination,
                *readResult,
                context
            );

            if (!destinationResult) {
                return std::unexpected(toExecutionError(
                    destinationResult.error()
                ));
            }

            return continueExecution;
        }

        case CsrOperation::WRITE: {
            const auto sources = csrAccess.getSources();

            if constexpr (Mode != ExecutionMode::Prepared) {
                if (sources.size() != 1 || csrAccess.hasDestination()) {
                    return std::unexpected(IRExecutionError{
                        .code = IRExecutionErrorCode::InvalidInstruction
                    });
                }

                const auto sourceType = std::visit(
                    [](const auto& operand) { return operand.type; },
                    sources.front()
                );
                if (sourceType != params.csr.type || getTypeBitWidth(sourceType) == 0) {
                    return std::unexpected(IRExecutionError{
                        .code = IRExecutionErrorCode::InvalidOperandType
                    });
                }
            }

            if constexpr (Mode == ExecutionMode::Validate) {
                return continueExecution;
            }

            auto& context = *executionContext;
            const auto valueResult = resolveOperand(
                sources.front(),
                context
            );

            if (!valueResult) {
                return std::unexpected(toExecutionError(
                    valueResult.error()
                ));
            }

            const auto writeResult = context.cpuState().writeCsr(
                params.csr.address,
                *valueResult
            );

            if (!writeResult) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::GuestCsrAccessFailed
                });
            }

            return continueExecution;
        }

        case CsrOperation::SWAP:
        case CsrOperation::SET_BITS:
        case CsrOperation::CLEAR_BITS: {
            const auto sources     = csrAccess.getSources();
            const auto destination = csrAccess.getDestination();

            if constexpr (Mode != ExecutionMode::Prepared) {
                if (sources.size() != 1 || !destination) {
                    return std::unexpected(IRExecutionError{
                        .code = IRExecutionErrorCode::InvalidInstruction
                    });
                }

                const auto sourceType = std::visit(
                    [](const auto& operand) { return operand.type; },
                    sources.front()
                );
                if (sourceType != params.csr.type || getTypeBitWidth(sourceType) == 0) {
                    return std::unexpected(IRExecutionError{
                        .code = IRExecutionErrorCode::InvalidOperandType
                    });
                }

                if (destination->type != params.csr.type) {
                    return std::unexpected(IRExecutionError{
                        .code = IRExecutionErrorCode::InvalidDestination
                    });
                }
            }

            if constexpr (Mode == ExecutionMode::Validate) {
                return continueExecution;
            }

            auto& context = *executionContext;
            const auto valueResult = resolveOperand(
                sources.front(),
                context
            );

            if (!valueResult) {
                return std::unexpected(toExecutionError(
                    valueResult.error()
                ));
            }

            const auto existingValue = context.getValue(*destination);
            if (existingValue || existingValue.error() != IRExecutionContextError::UndefinedSSAValue) {
                return std::unexpected(toExecutionError(
                    IRExecutionContextError::DuplicateSSAValue
                ));
            }

            const auto readResult = context.cpuState().readCsr(params.csr.address);

            if (!readResult) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::GuestCsrAccessFailed
                });
            }

            auto newValue = *valueResult;
            if (params.operation == CsrOperation::SET_BITS) {
                newValue = *readResult | *valueResult;
            } else if (params.operation == CsrOperation::CLEAR_BITS) {
                newValue = *readResult & ~*valueResult;
            }

            const auto writeResult = context.cpuState().writeCsr(
                params.csr.address,
                truncateToType(newValue, params.csr.type)
            );

            if (!writeResult) {
                return std::unexpected(IRExecutionError{
                    .code = IRExecutionErrorCode::GuestCsrAccessFailed
                });
            }

            const auto destinationResult = defineDestination(
                *destination,
                *readResult,
                context
            );

            if (!destinationResult) {
                return std::unexpected(toExecutionError(destinationResult.error()));
            }

            return continueExecution;
        }

        default:
            break;
    }

    return std::unexpected(IRExecutionError{
        .code = IRExecutionErrorCode::UnsupportedOperation
    });
}

}
}
