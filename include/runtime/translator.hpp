#ifndef RUNTIME_TRANSLATOR_HPP
#define RUNTIME_TRANSLATOR_HPP

#include <cstdint>
#include <cstddef>
#include <expected>
#include <optional>
#include <vector>
#include <limits>
#include <span>
#include <utility>


#include "translation_block.hpp"
#include "guest_memory.hpp"
#include "../arm64/machine_ir/machine_ir_pass_manager.hpp"
#include "../arm64/machine_ir/machine_ir_block.hpp"
#include "../arm64/machine_ir/instruction_selector.hpp"
#include "../arm64/encoder/encoder.hpp"
#include "../ir/ir_basic_block.hpp"
#include "../macos/memory_allocator.hpp"
#include "../riscv/ir_lifter.hpp"
#include "../riscv/decoder.hpp"

namespace xmyrarm {
namespace runtime {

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
};

using TranslationResult = std::expected<
    TranslationBlock,
    TranslationError
>;

using xmyrarm::riscv::RV32IM_ZbbDecoder;
using xmyrarm::riscv::RV32IM_ZbbIRLifter;
using xmyrarm::ir::ir_lifter::IRBlockBuilder;
using xmyrarm::arm64::ARM64InstructionSelector;
using xmyrarm::arm64::ARM64MachineIRPassManager;
using xmyrarm::arm64::ARM64Encoder;
using xmyrarm::macos::MacOSMemoryAllocator;
using xmyrarm::arm64::ARM64MachineIRBlock;

class Translator {
public:
    explicit Translator(
        RV32IM_ZbbDecoder&         decoder,
        RV32IM_ZbbIRLifter&        irLifter,
        ARM64InstructionSelector&  instructionSelector,
        ARM64MachineIRPassManager& passManager,
        ARM64Encoder&              encoder,
        MacOSMemoryAllocator&      memoryAllocator
    ) noexcept;

    [[nodiscard]]
    TranslationResult translate(
        std::uint64_t      guestPC,
        const GuestMemory& memory
    );

private:
    using EncodingResult = std::expected<
        std::vector<std::uint8_t>,
        TranslationError
    >;

    [[nodiscard]]
    EncodingResult encode(
        const ARM64MachineIRBlock& block,
        std::uint64_t              guestPC
    );

private:
    RV32IM_ZbbDecoder&         decoder_;
    RV32IM_ZbbIRLifter&        irLifter_;
    ARM64InstructionSelector&  instructionSelector_;
    ARM64MachineIRPassManager& passManager_;
    ARM64Encoder&              encoder_;
    MacOSMemoryAllocator&      memoryAllocator_;

    using BlockBuildResult = std::expected<ir::IRBasicBlock, TranslationError>;

    [[nodiscard]]
    BlockBuildResult buildBlock(
        std::uint64_t      guestPC,
        const GuestMemory& memory,
        std::optional<std::size_t> instructionLimit
    );

    [[nodiscard]]
    TranslationResult translateBlock(const ir::IRBasicBlock& irBlock);

    [[nodiscard]]
    static bool isRegisterAllocationFailure(
        const TranslationError& error
    ) noexcept;
};

}
}

#endif
