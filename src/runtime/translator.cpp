#include "runtime/translator.hpp"

#include <optional>
#include <span>
#include <utility>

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
    blockLifter_         ( decoder, irLifter   ),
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
        auto block = blockLifter_.build(guestPC, memory, instructionLimit);
        if (!block) {
            using B = BlockBuildErrorCode;
            using T = TranslationErrorCode;
            const auto& error = block.error();
            auto code = T::BlockBuildingFailed;
            if (error.code == B::InvalidGuestPC) {
                code = T::InvalidGuestPC;
            } else if (error.code == B::EmptyBlock) {
                code = T::EmptyIRBlock;
            }

            return std::unexpected(TranslationError{
                .code = code,
                .guestPC = error.guestPC,
                .instructionIndex = error.instructionIndex,
                .blockBuildError = error
            });
        }

        auto result = translateBlock(*block);

        if (result) {
            return result;
        }

        const auto instructionCount = block->getGuestBlockSize() / RV32BlockLifter::instructionSize;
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
