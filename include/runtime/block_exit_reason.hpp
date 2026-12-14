#ifndef RUNTIME_BLOCK_EXIT_REASON_HPP
#define RUNTIME_BLOCK_EXIT_REASON_HPP

#include <cstdint>

namespace xmyrarm {
namespace runtime {

enum class BlockExitReason : std::uint32_t {
    Continue = 0,
    Syscall,
    Breakpoint,
    MemoryFault,
    IllegalInstruction,
    InstructionAddressMisaligned
};

}
}

#endif