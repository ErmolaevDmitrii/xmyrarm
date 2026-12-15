#include "runtime/rv32_block_lifter.hpp"
#include "ir/lifter/ir_block_builder.hpp"
#include "riscv/decoder.hpp"
#include "riscv/ir_lifter.hpp"

namespace xmyrarm {
namespace runtime {

BlockBuildResult
RV32BlockLifter::build(
    std::uint64_t guestPC,
    const GuestMemory& memory,
    std::optional<std::size_t> instructionLimit
) {
    auto result = buildBlock(guestPC, memory, instructionLimit);

    if (!result && result.error().instructionIndex.value_or(0) > 0) {
        // Rebuild the valid prefix in case lifting the failed instruction emitted partial IR.
        return buildBlock(guestPC, memory, result.error().instructionIndex);
    }

    return result;
}

BlockBuildResult
RV32BlockLifter::buildBlock(
    std::uint64_t      guestPC,
    const GuestMemory& memory,
    std::optional<std::size_t> instructionLimit
) {
    using E = BlockBuildErrorCode;
    using ir::IRBasicBlock;
    using ir::ir_lifter::IRBlockBuilder;

    if (guestPC >= GuestMemory::addressSpaceSize ||
        guestPC % instructionSize != 0) {
        return std::unexpected(
            BlockBuildError {
                .code    = E::InvalidGuestPC,
                .guestPC = guestPC
            }
        );
    }

    IRBasicBlock   irBlock(guestPC);
    IRBlockBuilder builder(irBlock);

    std::uint32_t pc =
        static_cast<std::uint32_t>(guestPC);

    for (std::size_t index = 0;
         !instructionLimit || index < *instructionLimit;
         ++index) {

        auto bytesResult = memory.fetch(
            pc,
            instructionSize
        );

        if (!bytesResult) {
            return std::unexpected(
                BlockBuildError {
                    .code             = E::FetchFailed,
                    .guestPC          = pc,
                    .instructionIndex = index
                }
            );
        }

        auto decodeResult = decoder_.decode(
            *bytesResult
        );

        if (!decodeResult || !*decodeResult) {
            return std::unexpected(
                BlockBuildError {
                    .code             = E::DecodeFailed,
                    .guestPC          = pc,
                    .instructionIndex = index
                }
            );
        }

        const auto& instruction = **decodeResult;

        auto liftResult = irLifter_.lift(
            instruction,
            pc,
            builder
        );

        if (!liftResult) {
            return std::unexpected(
                BlockBuildError {
                    .code             = E::LiftFailed,
                    .guestPC          = pc,
                    .instructionIndex = index
                }
            );
        }

        pc += instructionSize;

        if (pc == 0 && !builder.isTerminated()) {
            builder.emitJump(builder.createImmediate(ir::IRType::U32, pc));
        }

        irBlock.advanceGuestSize(instructionSize);

        if (builder.isTerminated()) {
            break;
        }
    }

    if (irBlock.getGuestBlockSize() == 0) {
        return std::unexpected(
            BlockBuildError {
                .code    = E::EmptyBlock,
                .guestPC = guestPC
            }
        );
    }

    return irBlock;
}

}
}
