#ifndef RUNTIME_TRANSLATION_ERROR_HPP
#define RUNTIME_TRANSLATION_ERROR_HPP

#include <cstddef>
#include <cstdint>
#include <optional>

#include "rv32_block_lifter.hpp"
#include "../arm64/machine_ir/pass_error.hpp"

namespace xmyrarm::runtime {

enum class TranslationErrorCode : std::uint8_t {
    InvalidGuestPC,
    BlockBuildingFailed,
    EmptyIRBlock,
    InstructionSelectionFailed,
    MachineIRPassFailed,
    EmptyMachineIRBlock,
    EncodingFailed,
    InvalidEncodingSize,
    MemoryAllocationFailed,
    InvalidCodeRegion
};

struct TranslationError {
    TranslationErrorCode code;

    std::uint64_t guestPC{};

    std::optional<std::size_t> instructionIndex{};

    std::optional<arm64::PassError> passError{};
    std::optional<BlockBuildError>  blockBuildError{};
};

}

#endif
