#pragma once

#include <cstdint>

namespace xmyrarm {

enum class Architecture : std::uint64_t {
    rv32im_zbb,
    arm64,
    x86_64
};

}