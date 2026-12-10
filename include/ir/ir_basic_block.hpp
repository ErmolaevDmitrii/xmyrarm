#ifndef IR_IR_BASIC_BLOCK
#define IR_IR_BASIC_BLOCK

#include "instruction/ir_instruction.hpp"
#include <memory>
#include <utility>
#include <vector>
#include <span>
#include <cstddef>
#include <cstdint>

namespace xmyrarm {
namespace ir {

class IRBasicBlock {
public:
    using IRInstructionPtr = std::unique_ptr<IRInstruction>;

    explicit IRBasicBlock(uint64_t guestStartPC)
        : guestStartPC_   (guestStartPC),
          guestBlockSize_ (0)
        {}

    void append(IRInstructionPtr instruction);

    std::span<const IRInstructionPtr>
    getInstructions(void) const;

    std::size_t getInstructionsCount(void) const noexcept;

    std::size_t getGuestBlockSize(void) const noexcept;
    void advanceGuestSize(std::size_t bytes)  noexcept;

    std::uint64_t getGuestBlockStartPC(void) const noexcept;
    std::uint64_t getGuestBlockEndPC(void) const noexcept;

    bool isEmpty(void) const noexcept;
    bool isTerminated(void) const noexcept;

private:
    std::vector<IRInstructionPtr> instructions_;

    std::uint64_t guestStartPC_;
    std::size_t guestBlockSize_;
};

}
}

#endif