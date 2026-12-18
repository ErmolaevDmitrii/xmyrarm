cmake_minimum_required(VERSION 3.20)

project(xmyrarm LANGUAGES CXX)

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
    src/ir/ir_basic_block.cpp
    src/ir/lifter/ir_block_builder.cpp
    src/runtime/execution_engine.cpp
    src/runtime/guest_memory.cpp
    src/runtime/interpreter_block_executor.cpp
    src/runtime/rv32_block_lifter.cpp
    src/runtime/syscall_handler.cpp
    src/ir_interpreter/ir_interpreter_context.cpp
    src/ir_interpreter/ir_interpreter.cpp
    src/ir_interpreter/float32.cpp
)

target_include_directories(xmyrarm PRIVATE include)

target_link_libraries(xmyrarm PRIVATE elfio::elfio)

if(MSVC)
    target_compile_options(xmyrarm PRIVATE /W4)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(xmyrarm PRIVATE -Wall -Wextra)
endif()
