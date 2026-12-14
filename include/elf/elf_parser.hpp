#ifndef ELF_ELF_PARSER_HPP
#define ELF_ELF_PARSER_HPP

#include "elf/elf_image.hpp"


#include <elfio/elfio.hpp>
#include <cstring>
#include <utility>
#include <expected>
#include <filesystem>

namespace xmyrarm {
namespace elf {

enum class ELFParseError {
    LoadFailed,
    UnsupportedArchitecture,
    UnsupportedELFClass,
    UnsupportedEndianness,
    UnsupportedELFType,
    UnsupportedDynamicLinking,
    InvalidSegment,
    NoLoadableSegments,
    InvalidEntryPoint
};

using ELFParseResult =
    std::expected<ELFImage, ELFParseError>;

class ELFParser {
public:
    [[nodiscard]]
    ELFParseResult parse(
        const std::filesystem::path& path
    ) const;
};

}
}

#endif