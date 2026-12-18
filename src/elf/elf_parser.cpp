#include "elf/elf_parser.hpp"

namespace xmyrarm {
namespace elf {

ELFParseResult
ELFParser::parse(
    const std::filesystem::path& path
) const {
    using namespace ELFIO;
    using Error = ELFParseError;

    elfio reader;

    if (!reader.load(path.string())) {
        return std::unexpected(Error::LoadFailed);
    }

    if (reader.get_machine() != EM_RISCV) {
        return std::unexpected(
            Error::UnsupportedArchitecture
        );
    }

    if (reader.get_class() != ELFCLASS32) {
        return std::unexpected(
            Error::UnsupportedELFClass
        );
    }

    if (reader.get_encoding() != ELFDATA2LSB) {
        return std::unexpected(
            Error::UnsupportedEndianness
        );
    }

    if (reader.get_type() != ET_EXEC) {
        return std::unexpected(
            Error::UnsupportedELFType
        );
    }

    ELFImage image {
        .entryPoint = reader.get_entry(),
        .segments   = {}
    };

    for (const auto& segment : reader.segments) {
        if (segment->get_type() == PT_INTERP ||
            segment->get_type() == PT_DYNAMIC) {
            return std::unexpected(
                Error::UnsupportedDynamicLinking
            );
        }

        if (segment->get_type() != PT_LOAD) {
            continue;
        }

        const auto fileSize = segment->get_file_size();
        const auto memorySize = segment->get_memory_size();
        const auto address = segment->get_virtual_address();
        const auto flags = segment->get_flags();

        constexpr std::uint64_t addressLimit = 1ULL << 32;

        if (fileSize > memorySize ||
            address >= addressLimit ||
            memorySize > addressLimit - address) {
            return std::unexpected(
                Error::InvalidSegment
            );
        }

        ELFSegment result {
            .virtualAddress = address,
            .memorySize     = memorySize,
            .alignment      = segment->get_align(),

            .readable   = (flags & PF_R) != 0,
            .writable   = (flags & PF_W) != 0,
            .executable = (flags & PF_X) != 0,

            .data = {}
        };

        if (fileSize != 0) {
            if (fileSize > result.data.max_size()) {
                return std::unexpected(Error::InvalidSegment);
            }
            const auto hostFileSize = static_cast<std::size_t>(fileSize);
            const char* data = segment->get_data();

            if (data == nullptr) {
                return std::unexpected(
                    Error::InvalidSegment
                );
            }

            result.data.resize(hostFileSize);

            std::memcpy(
                result.data.data(),
                data,
                hostFileSize
            );
        }

        image.segments.push_back(std::move(result));
    }

    if (image.segments.empty()) {
        return std::unexpected(
            Error::NoLoadableSegments
        );
    }

    bool validEntryPoint = false;

    for (const auto& segment : image.segments) {
        if (segment.executable &&
            image.entryPoint >= segment.virtualAddress &&
            image.entryPoint - segment.virtualAddress
                < segment.memorySize) {
            validEntryPoint = true;
            break;
        }
    }

    if (!validEntryPoint) {
        return std::unexpected(
            Error::InvalidEntryPoint
        );
    }

    return image;
}

}
}
