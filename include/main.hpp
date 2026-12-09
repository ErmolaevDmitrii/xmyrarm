#include <iostream>
#include <print>
#include <unistd.h>
#include <pthread.h>
#include <sys/mman.h>
#include <cstring>
#include <cstdint>
#include <libkern/OSCacheControl.h>

const std::uint64_t pageSize =
    static_cast<std::uint64_t>(sysconf(_SC_PAGE_SIZE));

constexpr std::string xmyrarmLogStart = "<xmyrarm>";

int allocateJITRegion(void*& retAddr, const size_t& allocationSize);
int deallocateJITRegion(void* const& addr, const size_t& allocationSize);

extern "C" {
    extern const std::uint8_t jit_code_start[];
    extern const std::uint8_t jit_code_end[];
}

const size_t codeSize = 
    reinterpret_cast<std::uintptr_t>(jit_code_end  ) -
    reinterpret_cast<std::uintptr_t>(jit_code_start);
