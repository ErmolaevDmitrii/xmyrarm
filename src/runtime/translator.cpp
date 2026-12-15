#include "runtime/translator.hpp"
#include "runtime/guest_memory.hpp"
#include "ir/lifter/ir_block_builder.hpp"

namespace xmyrarm {
namespace runtime {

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
    static_assert(maxBlockInstructions_ > 0);

    std::size_t maxInstructions = maxBlockInstructions_;

    while (true) {
        auto result = translateBlock(
            guestPC,
            memory,
            maxInstructions
        );

        if (result) {
            return result;
        }

        if (!isRegisterAllocationFailure(result.error()) ||
            maxInstructions == 1) {
            return result;
        }

        maxInstructions /= 2;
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

TranslationResult
Translator::translateBlock(
    std::uint64_t      guestPC,
    const GuestMemory& memory,
    std::size_t        maxInstructions
) {
    using E = TranslationErrorCode;
    using ir::IRBasicBlock;

    constexpr std::size_t guestInstructionSize = 4;
    constexpr std::size_t codeAlignment = 4;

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
         index < maxInstructions;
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

        if (builder.isTerminated() || pc == 0) {
            break;
        }
    }

    const std::size_t guestSize =
        irBlock.getGuestBlockSize();

    if (guestSize == 0) {
        return std::unexpected(
            TranslationError {
                .code    = E::EmptyIRBlock,
                .guestPC = guestPC
            }
        );
    }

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
        guestSize,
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
