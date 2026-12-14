#ifndef ELF_ELF_IMAGE_HPP
#define ELF_ELF_IMAGE_HPP

#include <cstdint>
#include <vector>

namespace xmyrarm {
namespace elf {

struct ELFSegment {
    std::uint64_t virtualAddress;
    std::uint64_t memorySize;
    std::uint64_t alignment;

    bool readable;
    bool writable;
    bool executable;

    std::vector<std::uint8_t> data;
};

struct ELFImage {
    std::uint64_t entryPoint;

    std::vector<ELFSegment> segments;
};

}
}

#endif
