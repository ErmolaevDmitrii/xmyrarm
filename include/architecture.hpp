#pragma once

#include <cstdint>

namespace xmyrarm {

enum class Architecture : uint64_t {
    rv32i,
    arm64,
    x86_64
};

}