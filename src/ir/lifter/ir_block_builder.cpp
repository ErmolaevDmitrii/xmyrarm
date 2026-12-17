#include "ir/lifter/ir_block_builder.hpp"

namespace xmyrarm {
namespace ir {
namespace ir_lifter {

IRImmediate
IRBlockBuilder::createImmediate(
    IRType        type,
    std::uint64_t value
) const {
    return IRImmediate {
        .value = value,
        .type  = type
    };
}

IRValue
IRBlockBuilder::createValue(IRType type) {
    return IRValue {
        .id   = next_value_id_++,
        .type = type,
    };
}

IRValue
IRBlockBuilder::emitReadRegister(
    IRType        type,
    std::uint32_t reg
) {
    IRValue dst = createValue(type);

    emit(std::make_unique<IRReadRegisterInstruction>(
        IRGuestRegister{
            .id   = reg,
            .type = type
        },
        dst
    ));

    return dst;
}

void
IRBlockBuilder::emitWriteRegister(
    IRValue       value,
    std::uint32_t reg
) {
    emit(std::make_unique<IRWriteRegisterInstruction>(
        value,
        IRGuestRegister{
            .id   = reg,
            .type = value.type
        }
    ));
}

IRValue
IRBlockBuilder::emitArithmetic(
    ArithmeticOp op,
    IRType       type,
    IROperand    lhs,
    IROperand    rhs
) {
    IRValue dst = createValue(type);

    emit(std::make_unique<IRArithmeticInstruction>(
        op, dst, lhs, rhs
    ));

    return dst;
}

IRValue
IRBlockBuilder::emitLogic(
    LogicOp   op,
    IRType    type,
    IROperand lhs,
    IROperand rhs
) {
    IRValue dst = createValue(type);

    emit(std::make_unique<IRLogicInstruction>(
        op, dst, lhs, rhs
    ));

    return dst;
}

IRValue
IRBlockBuilder::emitShift(
    ShiftParameters params,
    IRType          type,
    IROperand       lhs,
    IROperand       rhs
) {
    IRValue dst = createValue(type);

    emit(std::make_unique<IRShiftInstruction>(
        params, dst, lhs, rhs
    ));

    return dst;
}

IRValue
IRBlockBuilder::emitCompare(
    CompareOp op,
    IRType    type,
    IROperand lhs,
    IROperand rhs
) {
    IRValue dst = createValue(type);

    emit(std::make_unique<IRCompareInstruction>(
        op, dst, lhs, rhs
    ));

    return dst;
}

IRValue
IRBlockBuilder::emitBitManipulation(BitManipulationOp op, IRType type, IROperand source) {
    const auto dst = createValue(type);
    emit(std::make_unique<IRBitManipulationInstruction>(
        op, dst, source
    ));
    return dst;
}

IRValue
IRBlockBuilder::emitLoad(
    LoadParameters params,
    IRType         type,
    IROperand      address
) {
    IRValue dst = createValue(type);

    emit(std::make_unique<IRLoadInstruction>(
        params, dst, address
    ));

    return dst;
}

void
IRBlockBuilder::emitStore(
    StoreParameters params,
    IROperand       address,
    IROperand       value
) {
    emit(std::make_unique<IRStoreInstruction>(
        params, value, address
    ));

    return;
}

void
IRBlockBuilder::emitBranch(
    BranchParameters params,
    IROperand        lhs,
    IROperand        rhs
) {
    emit(std::make_unique<IRBranchInstruction>(
        params, lhs, rhs
    ));

    return;
}

void
IRBlockBuilder::emitJump(
    IROperand                 target,
    std::optional<IRJumpLink> link
) {
    emit(std::make_unique<IRJumpInstruction>(
        target,
        link
    ));

    return;
}

void
IRBlockBuilder::emitEnvironmentCall(
    IRImmediate instructionPC,
    IRImmediate resumePC
) {
    emit(std::make_unique<IRSystemInstruction>(instructionPC, resumePC));
}

IRValue
IRBlockBuilder::emitLoadImmediate(IRImmediate value) {
    IRValue dst = createValue(value.type);
    emit(std::make_unique<IRSystemInstruction>(dst, value));
    return dst;
}

void
IRBlockBuilder::emit(IRInstructionPtr instruction) {
    [[maybe_unused]] const bool appended = block_.append(std::move(instruction));
    assert(appended);
}

IRValue
IRBlockBuilder::emitCsrRead(
    IRGuestCsr csr
) {
    IRValue dst = createValue(csr.type);
    emit(std::make_unique<IRCsrAccessInstruction>(
        CsrParameters{
            .operation = CsrOperation::READ,
            .csr       = csr
        },
        std::nullopt,
        dst
    ));

    return dst;
}

void
IRBlockBuilder::emitCsrWrite(
    IRGuestCsr csr,
    IROperand  value
) {
    emit(std::make_unique<IRCsrAccessInstruction>(
        CsrParameters{
            .operation = CsrOperation::WRITE,
            .csr       = csr
        },
        value,
        std::nullopt
    ));
    return;
}

IRValue
IRBlockBuilder::emitCsrSwap(
    IRGuestCsr csr,
    IROperand  value
) {
    IRValue dst = createValue(csr.type);
    emit(std::make_unique<IRCsrAccessInstruction>(
        CsrParameters{
            .operation = CsrOperation::SWAP,
            .csr       = csr
        },
        value,
        dst
    ));
    return dst;
}

IRValue
IRBlockBuilder::emitCsrSetBits(
    IRGuestCsr csr,
    IROperand  mask
) {
    IRValue dst = createValue(csr.type);
    emit(std::make_unique<IRCsrAccessInstruction>(
        CsrParameters{
            .operation = CsrOperation::SET_BITS,
            .csr       = csr
        },
        mask,
        dst
    ));
    return dst;
}

IRValue
IRBlockBuilder::emitCsrClearBits(
    IRGuestCsr csr,
    IROperand  mask
) {
    IRValue dst = createValue(csr.type);
    emit(std::make_unique<IRCsrAccessInstruction>(
        CsrParameters{
            .operation = CsrOperation::CLEAR_BITS,
            .csr       = csr
        },
        mask,
        dst
    ));
    return dst;
}


}
}
}
