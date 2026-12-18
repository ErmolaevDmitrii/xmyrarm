#ifndef RISCV_IR_LIFTER_HPP
#define RISCV_IR_LIFTER_HPP

#include "../ir/lifter/ir_lifter.hpp"
#include "../ir/lifter/ir_block_builder.hpp"
#include "../ir/ir_instruction.hpp"
#include "instruction.hpp"

namespace xmyrarm {
namespace riscv {

using ir::IRType;
using ir::IRValue;
using ir::IRImmediate;
using ir::IRGuestCsr;
using ir::IRGuestRegister;
using ir::IROperand;
using ir::ir_lifter::IRBlockBuilder;
using ir::ir_lifter::IRLifter;
using ir::ir_lifter::IRLiftResult;
using ir::ir_lifter::IRLiftError;

class RV32IM_ZbbIRLifter final : public IRLifter {
public:
    IRLiftResult lift(
        const Instruction&   instruction,
        const std::uint64_t& guestInstructionPC,
        IRBlockBuilder&      builder
    ) override;

private:
    using GuestInstruction = RV32IM_ZbbInstruction;

    IRLiftResult liftRegisterLogic(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder,
        ir::LogicOp operation
    );

    IRLiftResult liftRotate(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder
    );

    IRLiftResult liftBitManipulation(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder,
        ir::BitManipulationOp operation
    );

    IRLiftResult liftRegisterArithmetic(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder,
        ir::ArithmeticOp         operation
    );

    IRLiftResult liftAddi(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftAnd(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftOr(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftXor(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSll(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSrl(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSra(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSlli(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSrli(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSrai(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftAndi(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftOri(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftXori(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSlt(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSltu(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSlti(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSltiu(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLb(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLh(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLw(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLbu(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLhu(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSb(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSh(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSw(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBeq(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBne(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBlt(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBge(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBltu(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBgeu(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLui(
        const GuestInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftEcall(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftJal(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftJalr(
        const GuestInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftCsrrw(
        const GuestInstruction& instruction,
        IRBlockBuilder&         builder
    );

    IRLiftResult liftCsrrs(
        const GuestInstruction& instruction,
        IRBlockBuilder&         builder
    );

    IRLiftResult liftCsrrc(
        const GuestInstruction& instruction,
        IRBlockBuilder&         builder
    );

    IRLiftResult liftCsrrwi(
        const GuestInstruction& instruction,
        IRBlockBuilder&         builder
    );

    IRLiftResult liftCsrrsi(
        const GuestInstruction& instruction,
        IRBlockBuilder&         builder
    );

    IRLiftResult liftCsrrci(
        const GuestInstruction& instruction,
        IRBlockBuilder&         builder
    );

    IRLiftResult liftFloatMemory(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder
    );

    IRLiftResult liftFloatArithmetic(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder,
        ir::FloatArithmeticOp operation
    );

    IRLiftResult liftFloatFused(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder,
        ir::FloatFusedOp operation
    );

    IRLiftResult liftFloatSign(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder,
        ir::FloatSignOp operation
    );

    IRLiftResult liftFloatMinMax(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder,
        ir::FloatMinMaxOp operation
    );

    IRLiftResult liftFloatCompare(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder,
        ir::CompareOp operation,
        bool signaling
    );

    IRLiftResult liftFloatConvert(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder,
        IRType sourceType,
        IRType destinationType
    );

    IRLiftResult liftFloatMove(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder
    );

    IRLiftResult liftFloatClassify(
        const GuestInstruction& instruction,
        IRBlockBuilder& builder
    );

    IRValue ReadFloatRegister(std::uint8_t reg, IRBlockBuilder& builder);
    void WriteFloatRegister(std::uint8_t reg, IRValue value, IRBlockBuilder& builder);

    IROperand ReadRegister(
        const std::uint8_t& reg,
        const IRType&       type,
        IRBlockBuilder&     builder
    );

    void WriteRegister(
        const std::uint8_t& reg,
        const IRValue&      value,
        IRBlockBuilder&     builder
    );
};

}
}


#endif
