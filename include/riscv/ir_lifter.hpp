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
using ir::IROperand;
using ir::ir_lifter::IRBlockBuilder;
using ir::ir_lifter::IRLifter;
using ir::ir_lifter::IRLiftResult;
using ir::ir_lifter::IRLiftError;

class RV32IMIRLifter final : public IRLifter {
public:
    IRLiftResult lift(
        const Instruction&   instruction,
        const std::uint64_t& guestInstructionPC,
        IRBlockBuilder&      builder
    ) override;

private:
    IRLiftResult liftRegisterLogic(
        const RV32IMInstruction& instruction,
        IRBlockBuilder& builder,
        ir::LogicOp operation
    );

    IRLiftResult liftRotate(
        const RV32IMInstruction& instruction,
        IRBlockBuilder& builder
    );

    IRLiftResult liftBitManipulation(
        const RV32IMInstruction& instruction,
        IRBlockBuilder& builder,
        ir::BitManipulationOp operation
    );

    IRLiftResult liftRegisterArithmetic(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder,
        ir::ArithmeticOp         operation
    );

    IRLiftResult liftAddi(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftAnd(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftOr(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftXor(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSll(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSrl(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSra(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSlli(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSrli(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSrai(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftAndi(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftOri(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftXori(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSlt(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSltu(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSlti(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSltiu(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLb(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLh(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLw(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLbu(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLhu(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSb(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSh(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftSw(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBeq(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBne(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBlt(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBge(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBltu(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftBgeu(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftLui(
        const RV32IMInstruction& instruction,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftEcall(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftJal(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

    IRLiftResult liftJalr(
        const RV32IMInstruction& instruction,
        const std::uint64_t&     guestInstructionPC,
        IRBlockBuilder&          builder
    );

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
