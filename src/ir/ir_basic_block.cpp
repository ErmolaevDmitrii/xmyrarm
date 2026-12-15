#include "ir/ir_basic_block.hpp"

namespace xmyrarm {
namespace ir {

using IRInstructionPtr = IRBasicBlock::IRInstructionPtr;

bool
IRBasicBlock::append(IRInstructionPtr instruction) {
    if (isTerminated()) {
        return false;
    }

    if (instruction) {
        instruction->guestPC_ = getGuestBlockEndPC();
    }

    instructions_.push_back(
        std::move(instruction)
    );
    return true;
}

std::span<const IRInstructionPtr>
IRBasicBlock::getInstructions(void) const {
    return instructions_;
}

std::size_t
IRBasicBlock::getInstructionsCount(void) const noexcept {
    return instructions_.size();
}

std::size_t
IRBasicBlock::getGuestBlockSize(void) const noexcept {
    return guestBlockSize_;
}

void
IRBasicBlock::advanceGuestSize(std::size_t bytes) noexcept {
    guestBlockSize_ += bytes;
}

std::uint64_t
IRBasicBlock::getGuestBlockStartPC(void) const noexcept {
    return guestStartPC_;
}

std::uint64_t
IRBasicBlock::getGuestBlockEndPC(void) const noexcept {
    return guestStartPC_ + guestBlockSize_;
}

bool
IRBasicBlock::isEmpty(void) const noexcept {
    return instructions_.empty();
}

bool
IRBasicBlock::isTerminated(void) const noexcept {
    return !instructions_.empty() && instructions_.back() &&
           instructions_.back()->isTerminator();
}

}
}
