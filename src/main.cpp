#include "main.hpp"

int allocateJITRegion(void*& retAddr, const size_t& allocationSize) {    
    retAddr = nullptr;

    void *memory = mmap(
        // OS can select the most suitable virtual address for allocating and mapping a region 
        nullptr,  
        // size of allocation
        allocationSize, 
        // we need to execute this jit code, write it to this memory and read for hardware
        PROT_READ | PROT_WRITE | PROT_EXEC, 
        // MAP_ANONYMOUS for not relating to any file, 
        // MAP_PRIVATE to make it accessible to this process only, 
        // MAP_JIT is specifically for macos to make it specifically for jit code
        MAP_ANONYMOUS | MAP_PRIVATE | MAP_JIT, 
        // no file descriptor
        -1,
        // no offset for initialising the mapped region
        0
    );

    if (memory == MAP_FAILED) {
        std::perror("mmap");
        return -1;
    }

    retAddr = memory;
    return 0;
}

int deallocateJITRegion(void* const& addr, const size_t& allocationSize) {
    int unmapRetStatus = munmap(
        addr,
        allocationSize
    );

    if (unmapRetStatus != 0) {
        std::perror("munmap");
        return -1;
    }

    return 0;
}

int main() {
    std::println("{0} Page size in bytes: {1}", xmyrarmLogStart, pageSize);
    
    void *memory = nullptr;
    size_t memoryAllocSize = pageSize;

    int allocStatus = allocateJITRegion(memory, memoryAllocSize);

    if (allocStatus != 0) {
        std::println(
            "{0} Allocation failed with code {1}. Exiting...",
            xmyrarmLogStart,
            allocStatus 
        );

        return allocStatus;
    }

    std::println(
        "{0} mmap succeded with requested size {2}, returned address {1}", 
        xmyrarmLogStart, 
        memory, 
        memoryAllocSize
    );

    std::println(
        "{0} Obtained code size {1} bytes",
        xmyrarmLogStart,
        codeSize
    );

    if (codeSize > memoryAllocSize) {
        std::println("{0} Obtained code size is bigger than allocated size", xmyrarmLogStart);
        std::println("{0} Unmapping the mapped region...", xmyrarmLogStart);

        int deallocStatus = deallocateJITRegion(memory, memoryAllocSize);

        if (deallocStatus != 0) {
            std::println(
                "{0} Deallocation failed with code {1}. Exiting...",
                xmyrarmLogStart,
                deallocStatus 
            );

            return deallocStatus;
        }

        std::println("{0} munmap finished successfully! Exiting...", xmyrarmLogStart);
        return -1;
    }

    std::println("{0} Copying code to the mapped region...", xmyrarmLogStart);

    pthread_jit_write_protect_np(0);
    std::memcpy(memory, jit_code_start, codeSize);

    std::println("{0} Copying finished successfully", xmyrarmLogStart);

    std::println("{0} Locking region and invalidating icache for execution...", xmyrarmLogStart);

    pthread_jit_write_protect_np(1);
    sys_icache_invalidate(memory, codeSize);

    std::println("{0} Locked region and invalidated icache...", xmyrarmLogStart);

    std::println("{0} Executing the code...", xmyrarmLogStart);

    using JitFunction = std::uint32_t (*)(std::uint32_t, std::uint32_t);

    auto jitFunction = reinterpret_cast<JitFunction>(memory);
    std::uint32_t result = jitFunction(1, 2);

    std::println(
        "{0} Executed the code, result={1}", 
        xmyrarmLogStart, 
        result
    );

    std::println("{0} Unmapping the mapped region...", xmyrarmLogStart);

    int deallocStatus = deallocateJITRegion(memory, memoryAllocSize);

    if (deallocStatus != 0) {
        std::println(
            "{0} Deallocation failed with code {1}. Exiting...",
            xmyrarmLogStart,
            deallocStatus 
        );

        return deallocStatus;
    }

    std::println("{0} munmap finished successfully! Exiting...", xmyrarmLogStart);

    return 0;
}
