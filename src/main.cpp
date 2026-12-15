#include <iostream>
#include <memory>
#include <vector>
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <csignal>
#include <string_view>

#include "elf/elf_parser.hpp"

#include "riscv/decoder.hpp"
#include "riscv/ir_lifter.hpp"
#include "riscv/cpu_state.hpp"

#include "arm64/encoder/encoder.hpp"

#include "arm64/machine_ir/instruction_selector.hpp"
#include "arm64/machine_ir/machine_ir_pass_manager.hpp"

#include "macos/memory_allocator.hpp"

#include "runtime/guest_memory.hpp"
#include "runtime/translator.hpp"
#include "runtime/execution_engine.hpp"
#include "runtime/interpreter_block_executor.hpp"
#include "runtime/jit_block_executor.hpp"


using namespace xmyrarm;
using namespace xmyrarm::riscv;
using namespace xmyrarm::arm64;
using namespace xmyrarm::macos;
using namespace xmyrarm::runtime;


namespace {

enum class ExecutionMode {
    Interpreter,
    JIT
};

constexpr std::uint32_t stackTop = 0x80000000;
constexpr std::size_t   stackSize = 1ULL << 20;

constexpr std::size_t   jitMemorySize = 16ULL << 20;

constexpr std::uint32_t stackBottom =
    stackTop - stackSize;


// ============================================================
// Guest stack initialization
// ============================================================

bool
initializeGuestStack(
    GuestMemory& memory,
    CPUState&    cpuState,
    int          argc,
    char**       argv
) {
    auto stackResult = memory.mapRegion(
        stackBottom,
        stackSize,

        MemoryPermissions {
            .readable   = true,
            .writable   = true,
            .executable = false
        }
    );

    if (!stackResult) {
        std::cerr << "Failed to map guest stack\n";
        return false;
    }


    std::uint32_t sp = stackTop;

    std::vector<std::uint32_t> guestArgv(argc);


    // Copy argument strings into guest memory.

    for (int index = argc - 1; index >= 0; --index) {
        const std::size_t size =
            std::strlen(argv[index]) + 1;

        if (size > sp - stackBottom) {
            return false;
        }

        sp -= static_cast<std::uint32_t>(size);

        auto buffer = memory.write(sp, size);

        if (!buffer) {
            return false;
        }

        std::memcpy(
            buffer->data(),
            argv[index],
            size
        );

        guestArgv[index] = sp;
    }


    // Construct the initial guest stack:
    //
    // argc
    // argv[0]
    // argv[1]
    // ...
    // nullptr
    // envp nullptr
    // AT_NULL
    // 0

    std::vector<std::uint32_t> stackWords;

    stackWords.reserve(
        guestArgv.size() + 5
    );

    stackWords.push_back(
        static_cast<std::uint32_t>(argc)
    );

    stackWords.insert(
        stackWords.end(),
        guestArgv.begin(),
        guestArgv.end()
    );

    stackWords.push_back(0); // argv terminator
    stackWords.push_back(0); // envp terminator
    stackWords.push_back(0); // AT_NULL
    stackWords.push_back(0); // AT_NULL value


    const std::size_t frameSize =
        stackWords.size() * sizeof(std::uint32_t);

    if (frameSize > sp - stackBottom) {
        return false;
    }

    sp -= static_cast<std::uint32_t>(frameSize);


    // RISC-V ABI requires 16-byte stack alignment.

    sp &= ~std::uint32_t{15};

    if (sp < stackBottom) {
        return false;
    }


    auto frame = memory.write(
        sp,
        frameSize
    );

    if (!frame) {
        return false;
    }


    // Store RV32 little-endian stack words.

    for (std::size_t index = 0;
         index < stackWords.size();
         ++index) {

        const auto value = stackWords[index];

        for (unsigned byte = 0; byte < 4; ++byte) {
            (*frame)[index * 4 + byte] =
                static_cast<std::uint8_t>(
                    value >> (byte * 8)
                );
        }
    }


    // x2 is the guest stack pointer.
    return cpuState.writeRegister(2, sp) == CPUState::WriteRegisterResult::OK;
}


// ============================================================
// Execution error reporting
// ============================================================

void
printBlockBuildError(const BlockBuildError& error) {
    std::cerr << "Block build error code: "
              << static_cast<unsigned>(error.code) << '\n';

    if (error.instructionIndex) {
        std::cerr << "Guest instruction index: " << *error.instructionIndex << '\n';
    }
}

void
printExecutionError(
    const ExecutionError& error
) {
    std::cerr
        << "Execution failed\n"
        << "Guest PC: 0x"
        << std::hex
        << error.guestPC
        << std::dec
        << '\n'
        << "Execution error code: "
        << static_cast<unsigned>(error.code)
        << '\n';

    if (error.blockBuildError) {
        printBlockBuildError(*error.blockBuildError);
    }

    if (error.interpretationError) {
        const auto& irError = *error.interpretationError;
        std::cerr << "IR execution error code: "
                  << static_cast<unsigned>(irError.code) << '\n';
        if (irError.contextError) {
            std::cerr << "IR context error code: "
                      << static_cast<unsigned>(*irError.contextError) << '\n';
        }
        if (irError.memoryError) {
            std::cerr << "Guest memory error code: "
                      << static_cast<unsigned>(*irError.memoryError) << '\n';
        }
    }

    if (!error.translationError) {
        return;
    }

    const auto& translationError =
        *error.translationError;

    std::cerr
        << "Translation error code: "
        << static_cast<unsigned>(
            translationError.code
        )
        << '\n'
        << "Translation error PC: 0x"
        << std::hex
        << translationError.guestPC
        << std::dec
        << '\n';

    if (translationError.blockBuildError) {
        printBlockBuildError(*translationError.blockBuildError);
    } else if (translationError.instructionIndex) {
        std::cerr
            << "Instruction index: "
            << *translationError.instructionIndex
            << '\n';
    }

    if (translationError.passError) {
        const auto& passError =
            *translationError.passError;

        std::cerr
            << "Failed pass: "
            << passError.passName
            << '\n'
            << "Pass error code: "
            << static_cast<unsigned>(passError.code)
            << '\n';
    }
}

int
runGuest(BlockExecutor& executor, CPUState& cpuState) {
    ExecutionEngine engine{executor};
    auto result = engine.runProgram(cpuState);

    if (!result) {
        printExecutionError(result.error());
        return EXIT_FAILURE;
    }

    return static_cast<int>(*result & 0xFFu);
}

int
runJIT(
    RV32IM_ZbbCPUState& cpuState,
    GuestMemory& guestMemory,
    RV32IM_ZbbDecoder& decoder,
    RV32IM_ZbbIRLifter& irLifter
) {
    MacOSMemoryAllocator memoryAllocator(jitMemorySize);
    if (memoryAllocator.getCapacity() != jitMemorySize) {
        std::cerr << "JIT memory allocation failed\n";
        return EXIT_FAILURE;
    }

    const auto registersOffset = cpuState.getRegisterOffset(0);
    if (!registersOffset) {
        std::cerr << "Guest register storage offset unavailable\n";
        return EXIT_FAILURE;
    }

    ARM64InstructionSelector instructionSelector;
    ARM64Encoder encoder;
    ARM64MachineIRPassManager passManager{*registersOffset, cpuState.getPCOffset()};
    Translator translator{decoder, irLifter, instructionSelector, passManager,
                          encoder, memoryAllocator};
    JITBlockExecutor executor{translator, guestMemory};
    return runGuest(executor, cpuState);
}

}


// ============================================================
// Main
// ============================================================

int main(int argc, char** argv) {

    // 1. Validate command-line arguments.

    ExecutionMode mode = ExecutionMode::Interpreter;
    int guestIndex = 1;
    if (guestIndex < argc) {
        const std::string_view option = argv[guestIndex];
        if (option == "--mode=jit") {
            mode = ExecutionMode::JIT;
            ++guestIndex;
        } else if (option == "--mode=interpreter") {
            ++guestIndex;
        }
    }

    if (guestIndex < argc && std::string_view(argv[guestIndex]) == "--") {
        ++guestIndex;
    } else if (guestIndex < argc && std::string_view(argv[guestIndex]).starts_with("--")) {
        std::cerr << "Invalid emulator option: " << argv[guestIndex] << '\n';
        return EXIT_FAILURE;
    }

    if (guestIndex >= argc) {
        std::cerr << "Usage: " << argv[0]
                  << " [--mode=interpreter|--mode=jit] [--] <riscv-elf> [arguments...]\n";
        return EXIT_FAILURE;
    }


    // Let failed pipe writes return EPIPE instead of
    // terminating the host process.

    std::signal(SIGPIPE, SIG_IGN);


    // 2. Parse guest ELF.

    elf::ELFParser elfParser;

    auto elfResult = elfParser.parse(argv[guestIndex]);

    if (!elfResult) {
        std::cerr
            << "ELF parsing failed: "
            << static_cast<unsigned>(
                elfResult.error()
            )
            << '\n';

        return EXIT_FAILURE;
    }

    const auto& elfImage = *elfResult;


    // 3. Initialize guest memory.

    GuestMemory guestMemory;

    auto memoryResult =
        guestMemory.initialize();

    if (!memoryResult) {
        std::cerr
            << "Guest memory initialization failed\n";

        return EXIT_FAILURE;
    }


    // 4. Map loadable ELF segments.

    for (const auto& segment : elfImage.segments) {
        if (segment.memorySize == 0) {
            continue;
        }

        auto result = guestMemory.mapRegion(
            segment.virtualAddress,
            segment.memorySize,

            MemoryPermissions {
                .readable   = segment.readable,
                .writable   = segment.writable,
                .executable = segment.executable
            },

            segment.data
        );

        if (!result) {
            std::cerr
                << "Failed to map ELF segment at 0x"
                << std::hex
                << segment.virtualAddress
                << std::dec
                << '\n';

            return EXIT_FAILURE;
        }
    }


    // 5. Initialize guest CPU state.

    RV32IM_ZbbCPUState cpuState{};

    cpuState.setPC(
        elfImage.entryPoint
    );


    // Validate the entry point.

    if (!guestMemory.fetch(
            cpuState.getPC(),
            4
        )) {
        std::cerr
            << "Invalid ELF entry point\n";

        return EXIT_FAILURE;
    }


    // 6. Initialize the guest stack.
    //
    // The guest receives the ELF path as argv[0].

    if (!initializeGuestStack(
            guestMemory,
            cpuState,
            argc - guestIndex,
            argv + guestIndex
        )) {

        std::cerr
            << "Guest stack initialization failed\n";

        return EXIT_FAILURE;
    }


    RV32IM_ZbbDecoder decoder;
    RV32IM_ZbbIRLifter irLifter;
    if (mode == ExecutionMode::JIT) {
        return runJIT(cpuState, guestMemory, decoder, irLifter);
    }

    RV32BlockLifter blockLifter{decoder, irLifter};
    InterpreterBlockExecutor executor{blockLifter, guestMemory};
    return runGuest(executor, cpuState);
}
