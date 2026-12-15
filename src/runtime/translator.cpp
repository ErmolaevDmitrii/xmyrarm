#include "runtime/translator.hpp"
#include "runtime/guest_memory.hpp"
#include "ir/lifter/ir_block_builder.hpp"

namespace xmyrarm {
namespace runtime {

namespace {

constexpr std::size_t guestInstructionSize = 4;

}

Translator::Translator(
    RV32IM_ZbbDecoder&         decoder,
    RV32IM_ZbbIRLifter&        irLifter,
    ARM64InstructionSelector&  instructionSelector,
    ARM64MachineIRPassManager& passManager,
    ARM64Encoder&              encoder,
    MacOSMemoryAllocator&      memoryAllocator
) noexcept :
    decoder_             ( decoder             ),
    irLifter_            ( irLifter            ),
    instructionSelector_ ( instructionSelector ),
    passManager_         ( passManager         ),
    encoder_             ( encoder             ),
    memoryAllocator_     ( memoryAllocator     )
{}

TranslationResult
Translator::translate(
    std::uint64_t      guestPC,
    const GuestMemory& memory
) {
    std::optional<std::size_t> instructionLimit;

    while (true) {
        auto block = buildBlock(guestPC, memory, instructionLimit);
        if (!block) {
            const auto& error = block.error();
            if (error.code == TranslationErrorCode::BlockBuildingFailed &&
                error.instructionIndex.value_or(0) > 0) {
                // Execute the valid prefix before retrying the failed instruction at its PC.
                instructionLimit = error.instructionIndex;
                continue;
            }
            return std::unexpected(error);
        }

        auto result = translateBlock(*block);

        if (result) {
            return result;
        }

        const auto instructionCount = block->getGuestBlockSize() / guestInstructionSize;
        if (!isRegisterAllocationFailure(result.error()) ||
            instructionCount == 1) {
            return result;
        }

        instructionLimit = instructionCount / 2;
    }
}

bool
Translator::isRegisterAllocationFailure(
    const TranslationError& error
) noexcept {
    return error.code == TranslationErrorCode::MachineIRPassFailed &&
           error.passError.has_value() &&
           error.passError->code ==
               arm64::PassErrorCode::RegisterPressureExceeded;
}

Translator::BlockBuildResult
Translator::buildBlock(
    std::uint64_t      guestPC,
    const GuestMemory& memory,
    std::optional<std::size_t> instructionLimit
) {
    using E = TranslationErrorCode;
    using ir::IRBasicBlock;

    if (guestPC > std::numeric_limits<std::uint32_t>::max() ||
        guestPC % guestInstructionSize != 0) {
        return std::unexpected(
            TranslationError {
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
            guestInstructionSize
        );

        if (!bytesResult) {
            return std::unexpected(
                TranslationError {
                    .code             = E::BlockBuildingFailed,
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
                TranslationError {
                    .code             = E::BlockBuildingFailed,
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
                TranslationError {
                    .code             = E::BlockBuildingFailed,
                    .guestPC          = pc,
                    .instructionIndex = index
                }
            );
        }

        irBlock.advanceGuestSize(
            guestInstructionSize
        );

        pc += guestInstructionSize;

        if (builder.isTerminated()) {
            break;
        }
        if (pc == 0) {
            builder.emitJump(builder.createImmediate(ir::IRType::U32, pc));
            break;
        }
    }

    if (irBlock.getGuestBlockSize() == 0) {
        return std::unexpected(
            TranslationError {
                .code    = E::EmptyIRBlock,
                .guestPC = guestPC
            }
        );
    }

    return irBlock;
}

TranslationResult
Translator::translateBlock(const ir::IRBasicBlock& irBlock) {
    using E = TranslationErrorCode;
    constexpr std::size_t codeAlignment = 4;
    const auto guestPC = irBlock.getGuestBlockStartPC();

    auto selectionResult =
        instructionSelector_.select(irBlock);

    if (!selectionResult || !*selectionResult) {
        return std::unexpected(
            TranslationError {
                .code    = E::InstructionSelectionFailed,
                .guestPC = guestPC
            }
        );
    }

    auto* machineBlock =
        dynamic_cast<ARM64MachineIRBlock*>(
            selectionResult->get()
        );

    if (machineBlock == nullptr) {
        return std::unexpected(
            TranslationError {
                .code    = E::InstructionSelectionFailed,
                .guestPC = guestPC
            }
        );
    }

    auto passResult = passManager_.run(
        *machineBlock
    );

    if (!passResult) {
        return std::unexpected(
            TranslationError {
                .code      = E::MachineIRPassFailed,
                .guestPC   = guestPC,
                .passError = std::move(passResult.error())
            }
        );
    }

    if (machineBlock->size() == 0) {
        return std::unexpected(
            TranslationError {
                .code    = E::EmptyMachineIRBlock,
                .guestPC = guestPC
            }
        );
    }

    auto encodingResult = encode(
        *machineBlock,
        guestPC
    );

    if (!encodingResult) {
        return std::unexpected(
            std::move(encodingResult.error())
        );
    }

    const auto& bytes = *encodingResult;

    auto allocationResult = memoryAllocator_.store(
        std::span<const std::uint8_t>{bytes},
        codeAlignment
    );

    if (!allocationResult) {
        return std::unexpected(
            TranslationError {
                .code    = E::MemoryAllocationFailed,
                .guestPC = guestPC
            }
        );
    }

    const auto& codeRegion = *allocationResult;

    if (codeRegion.addr == nullptr ||
        reinterpret_cast<std::uintptr_t>(
            codeRegion.addr
        ) % codeAlignment != 0) {
        return std::unexpected(
            TranslationError {
                .code    = E::InvalidCodeRegion,
                .guestPC = guestPC
            }
        );
    }

    return TranslationBlock{
        guestPC,
        irBlock.getGuestBlockSize(),
        bytes.size(),
        reinterpret_cast<TranslationBlockEntry>(
            const_cast<void*>(codeRegion.addr)
        )
    };
}

Translator::EncodingResult
Translator::encode(
    const ARM64MachineIRBlock& block,
    std::uint64_t              guestPC
) {
    using E = TranslationErrorCode;

    constexpr std::size_t instructionSize = 4;

    const auto instructions = block.getInstructions();

    std::vector<std::uint8_t> bytes;

    bytes.reserve(
        instructions.size() * instructionSize
    );

    for (std::size_t index = 0;
         index < instructions.size();
         ++index) {

        const auto& instruction = instructions[index];

        auto encodingResult = encoder_.encode(
            instruction
        );

        if (!encodingResult) {
            return std::unexpected(
                TranslationError {
                    .code             = E::EncodingFailed,
                    .guestPC          = guestPC,
                    .instructionIndex = index
                }
            );
        }

        const auto& instructionBytes =
            *encodingResult;

        if (instructionBytes.size() != instructionSize) {
            return std::unexpected(
                TranslationError {
                    .code             = E::InvalidEncodingSize,
                    .guestPC          = guestPC,
                    .instructionIndex = index
                }
            );
        }

        bytes.insert(
            bytes.end(),
            instructionBytes.begin(),
            instructionBytes.end()
        );
    }

    return bytes;
}

}
}
