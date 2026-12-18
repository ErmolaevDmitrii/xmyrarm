#include "runtime/syscall_handler.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>

namespace xmyrarm {
namespace runtime {

namespace {

constexpr std::uint8_t a0 = 10;
constexpr std::uint8_t a1 = 11;
constexpr std::uint8_t a2 = 12;
constexpr std::uint8_t a7 = 17;

enum class GuestErrno : std::int32_t {
    Interrupted       = 4,
    IOError           = 5,
    BadFileDescriptor = 9,
    TryAgain          = 11,
    BadAddress        = 14,
    InvalidArgument   = 22,
    BrokenPipe        = 32,
    NotImplemented    = 38
};

constexpr std::int32_t
fail(GuestErrno error) noexcept {
    return -static_cast<std::int32_t>(error);
}

std::int32_t
translateHostError(int error) noexcept {
    switch (error) {
#ifdef EINTR
        case EINTR:
            return fail(GuestErrno::Interrupted);
#endif

#ifdef EBADF
        case EBADF:
            return fail(GuestErrno::BadFileDescriptor);
#endif

#ifdef EAGAIN
        case EAGAIN:
            return fail(GuestErrno::TryAgain);
#endif

#ifdef EFAULT
        case EFAULT:
            return fail(GuestErrno::BadAddress);
#endif

#ifdef EINVAL
        case EINVAL:
            return fail(GuestErrno::InvalidArgument);
#endif

#ifdef EPIPE
        case EPIPE:
            return fail(GuestErrno::BrokenPipe);
#endif

        default:
            return fail(GuestErrno::IOError);
    }
}

constexpr std::uint32_t maxIOSize = 0x7FFFF000;

}

SyscallResult
SyscallHandler::handle(
    CPUState&    cpuState,
    GuestMemory& memory
) {
    const auto number = cpuState.readRegister(a7);
    const auto rawArg0 = cpuState.readRegister(a0);
    const auto rawArg1 = cpuState.readRegister(a1);
    const auto rawArg2 = cpuState.readRegister(a2);

    std::int32_t result = fail(GuestErrno::InvalidArgument);
    if (number && rawArg0 && rawArg1 && rawArg2) {
        const auto syscall = static_cast<SyscallNumber>(*number);
        const auto arg0 = static_cast<std::uint32_t>(*rawArg0);
        const auto arg1 = static_cast<std::uint32_t>(*rawArg1);
        const auto arg2 = static_cast<std::uint32_t>(*rawArg2);

        switch (syscall) {

            case SyscallNumber::Read:
                result = handleRead(
                    arg0,
                    arg1,
                    arg2,
                    memory
                );
                break;

            case SyscallNumber::Write:
                result = handleWrite(
                    arg0,
                    arg1,
                    arg2,
                    memory
                );
                break;

            case SyscallNumber::Exit:
                return arg0;

            default:
                result = fail(
                    GuestErrno::NotImplemented
                );
                break;
        }
    }

    static_cast<void>(cpuState.writeRegister(
        a0,
        static_cast<std::uint32_t>(result)
    ));

    cpuState.setPC(
        static_cast<std::uint32_t>(
            cpuState.getPC() + 4
        )
    );

    return std::nullopt;
}

std::int32_t
SyscallHandler::handleRead(
    std::uint32_t fd,
    std::uint32_t address,
    std::uint32_t size,
    GuestMemory&  memory
) {
    if (fd != 0) {
        return fail(
            GuestErrno::BadFileDescriptor
        );
    }

    if (size == 0) {
        return 0;
    }

    size = std::min(size, maxIOSize);

    auto buffer = memory.write(
        address,
        size
    );

    if (!buffer) {
        return fail(
            GuestErrno::BadAddress
        );
    }

    std::clearerr(stdin);
    errno = 0;
    const auto bytesRead = std::fread(buffer->data(), 1, buffer->size(), stdin);
    if (bytesRead == 0 && std::ferror(stdin)) {
        return translateHostError(errno);
    }

    return static_cast<std::int32_t>(
        bytesRead
    );
}

std::int32_t
SyscallHandler::handleWrite(
    std::uint32_t      fd,
    std::uint32_t      address,
    std::uint32_t      size,
    const GuestMemory& memory
) {
    std::FILE* stream;

    switch (fd) {
        case 1:
            stream = stdout;
            break;

        case 2:
            stream = stderr;
            break;

        default:
            return fail(
                GuestErrno::BadFileDescriptor
            );
    }

    if (size == 0) {
        return 0;
    }

    size = std::min(size, maxIOSize);

    auto buffer = memory.read(
        address,
        size
    );

    if (!buffer) {
        return fail(
            GuestErrno::BadAddress
        );
    }

    std::clearerr(stream);
    errno = 0;
    const auto bytesWritten = std::fwrite(buffer->data(), 1, buffer->size(), stream);
    if (bytesWritten == 0 || (bytesWritten == buffer->size() && std::fflush(stream) == EOF)) {
        return translateHostError(errno);
    }

    return static_cast<std::int32_t>(
        bytesWritten
    );
}

}
}
