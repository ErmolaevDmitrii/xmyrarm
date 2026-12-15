cmake_minimum_required(VERSION 3.20)

project(xmyrarm LANGUAGES CXX ASM)

include(FetchContent)

FetchContent_Declare(
    elfio
    GIT_REPOSITORY https://github.com/serge1/ELFIO.git
    GIT_TAG        Release_3.12
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(elfio)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(xmyrarm
    src/main.cpp
    src/elf/elf_parser.cpp
    src/riscv/decoder.cpp
    src/riscv/ir_lifter.cpp
    src/arm64/instruction/instruction_operand.cpp
    src/arm64/instruction/instruction.cpp
    src/arm64/encoder/encoder_immediates.cpp
    src/arm64/encoder/encoder.cpp
    src/arm64/machine_ir/instruction_selector.cpp
    src/arm64/machine_ir/machine_ir_pass_manager.cpp
    src/arm64/machine_ir/register_liveness_pass.cpp
    src/arm64/machine_ir/register_allocation_pass.cpp
    src/arm64/machine_ir/block_exit_lowering_pass.cpp
    src/arm64/machine_ir/verify_encodable_pass.cpp
    src/arm64/machine_ir/memory_lowering_pass.cpp
    src/macos/memory_allocator.cpp
    src/ir/ir_basic_block.cpp
    src/ir/lifter/ir_block_builder.cpp
    src/runtime/execution_engine.cpp
    src/runtime/guest_memory.cpp
    src/runtime/interpreter_block_executor.cpp
    src/runtime/jit_block_executor.cpp
    src/runtime/rv32_block_lifter.cpp
    src/runtime/syscall_handler.cpp
    src/runtime/translator.cpp
    src/ir_interpreter/ir_interpreter_context.cpp
    src/ir_interpreter/ir_interpreter.cpp
)

target_include_directories(xmyrarm PRIVATE include)

target_link_libraries(xmyrarm PRIVATE
    elfio::elfio
)

target_compile_options(xmyrarm PRIVATE
    -Wall
    -Wextra
#    -Wpedantics
)
