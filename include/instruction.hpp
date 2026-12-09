#ifndef INSTRUCTION_HPP
#define INSTRUCTION_HPP

#include <cstddef>
#include "architecture.hpp"

namespace xmyrarm {

class Instruction {
public:
    virtual ~Instruction() = default;

    [[nodiscard]]
    virtual Architecture architecture() const noexcept = 0;

    [[nodiscard]]
    virtual std::size_t size() const noexcept = 0;
};

}

#endif