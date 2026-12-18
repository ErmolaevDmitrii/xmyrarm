#ifndef IR_LIFTER_IR_BLOCK_BUILDER_HPP
#define IR_LIFTER_IR_BLOCK_BUILDER_HPP

#include <memory>
#include <cstdint>
#include <cstddef>
#include <assert.h>

#include "../ir_instruction.hpp"
#include "../ir_basic_block.hpp"

namespace xmyrarm {
namespace ir {
namespace ir_lifter {

class IRBlockBuilder {
public:
    using IRInstructionPtr = std::unique_ptr<IRInstruction>;

    explicit IRBlockBuilder(IRBasicBlock& block)
        : next_value_id_ (0),
          block_         (block)
        {}

    explicit IRBlockBuilder(const IRBlockBuilder&) = delete;
    IRBlockBuilder& operator=(const IRBlockBuilder&) = delete;

    IRImmediate createImmediate(
        IRType        type,
        std::uint64_t value
    ) const;

    IRValue emitReadRegister(
        IRType        type,
        std::uint32_t reg,
        IRRegisterClass registerClass = IRRegisterClass::GENERAL_PURPOSE
    );

    void emitWriteRegister(
        IRValue       value,
        std::uint32_t reg,
        IRRegisterClass registerClass = IRRegisterClass::GENERAL_PURPOSE
    );

    IRValue emitCsrRead(
        IRGuestCsr csr
    );

    void emitCsrWrite(
        IRGuestCsr csr,
        IROperand  value
    );

    IRValue emitCsrSwap(
        IRGuestCsr csr,
        IROperand  value
    );

    IRValue emitCsrSetBits(
        IRGuestCsr csr,
        IROperand  mask
    );

    IRValue emitCsrClearBits(
        IRGuestCsr csr,
        IROperand  mask
    );

    IRValue emitArithmetic(
        ArithmeticOp op,
        IRType       type,
        IROperand    lhs,
        IROperand    rhs
    );

    IRValue emitLogic(
        LogicOp   op,
        IRType    type,
        IROperand lhs,
        IROperand rhs
    );

    IRValue emitShift(
        ShiftParameters params,
        IRType          type,
        IROperand       lhs,
        IROperand       rhs
    );

    IRValue emitCompare(
        CompareOp op,
        IRType    type,
        IROperand lhs,
        IROperand rhs
    );

    IRValue emitBitManipulation(
        BitManipulationOp op,
        IRType            type,
        IROperand         source
    );

    IRValue emitFloatArithmetic(
        FloatArithmeticParameters params,
        IROperand lhs,
        std::optional<IROperand> rhs = std::nullopt
    );

    IRValue emitFloatFused(
        FloatFusedParameters params,
        IROperand lhs,
        IROperand rhs,
        IROperand addend
    );

    IRValue emitFloatSign(
        FloatSignParameters params,
        IROperand magnitude,
        IROperand sign
    );

    IRValue emitFloatMinMax(
        FloatMinMaxParameters params,
        IROperand lhs,
        IROperand rhs
    );

    IRValue emitFloatCompare(
        FloatCompareParameters params,
        IROperand lhs,
        IROperand rhs
    );

    IRValue emitFloatConvert(
        FloatConvertParameters params,
        IROperand source
    );

    IRValue emitFloatClassify(
        FloatClassifyParameters params,
        IROperand source
    );

    IRValue emitBitcast(
        BitcastParameters params,
        IROperand source
    );

    IRValue emitLoad(
        LoadParameters params,
        IRType         type,
        IROperand      address
    );

    void emitStore(
        StoreParameters params,
        IROperand       address,
        IROperand       value
    );

    void emitBranch(
        BranchParameters params,
        IROperand        lhs,
        IROperand        rhs
    );

    void emitJump(
        IROperand                 target,
        std::optional<IRJumpLink> link = std::nullopt
    );

    IRValue emitLoadImmediate(IRImmediate value);

    void emitEnvironmentCall(IRImmediate instructionPC, IRImmediate resumePC);

    bool isTerminated(void) const noexcept {
        return block_.isTerminated();
    }

private:
    std::uint64_t next_value_id_;
    IRBasicBlock& block_;

    IRValue createValue(IRType type);

    void emit(IRInstructionPtr instruction);
};

}
}
}

#endif
