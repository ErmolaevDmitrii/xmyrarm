#ifndef RUNTIME_SYSCALL_HANDLER_HPP
#define RUNTIME_SYSCALL_HANDLER_HPP

#include <cstdint>
#include <optional>
#include <unistd.h>
#include <cerrno>
#include <algorithm>

#include "../cpu_state.hpp"
#include "guest_memory.hpp"

namespace xmyrarm {
namespace runtime {

enum class SyscallNumber : std::uint32_t {
    Read  = 63,
    Write = 64,
    Exit  = 93
};

using SyscallResult = std::optional<std::uint32_t>;

class SyscallHandler final {
public:
    SyscallHandler() = default;

    [[nodiscard]]
    SyscallResult handle(
        CPUState&    cpuState,
        GuestMemory& memory
    );

private:
    [[nodiscard]]
    static std::int32_t handleRead(
        std::uint32_t fd,
        std::uint32_t address,
        std::uint32_t size,
        GuestMemory&  memory
    );

    [[nodiscard]]
    static std::int32_t handleWrite(
        std::uint32_t      fd,
        std::uint32_t      address,
        std::uint32_t      size,
        const GuestMemory& memory
    );
};

}
}

#endif