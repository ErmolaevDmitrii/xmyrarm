#ifndef MACHINE_IR_MACHINE_IR_BLOCK_HPP
#define MACHINE_IR_MACHINE_IR_BLOCK_HPP

#include <cstddef>

namespace xmyrarm {

class MachineIRBlock {
public:
    MachineIRBlock() = default;
    virtual ~MachineIRBlock() = default;

    [[nodiscard]]
    virtual std::size_t size() const noexcept = 0;

    [[nodiscard]]
    bool isEmpty() const noexcept {
        return size() == 0;
    }

    virtual void clear() noexcept = 0;
};

}

#endif