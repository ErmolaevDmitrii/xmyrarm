
#include "interpreter/ir_execution_context.hpp"

namespace xmyrarm {
namespace interpreter {

void
IRExecutionContext::beginBlock(std::size_t instructionCount) {
    if (instructionCount > values_.slots_.size()) {
        values_.slots_.resize(instructionCount);
    }

    if (++values_.generation_ == 0) {
        for (auto& slot : values_.slots_) {
            slot.generation = 0;
        }
        values_.generation_ = 1;
    }

    values_.sparseValues_.clear();
}

IRExecutionContext::GetValueResult
IRExecutionContext::getValue(
    const IRValue& id
) const {
    const IRValueStorage::RuntimeValue* value = nullptr;
    if (id.id < values_.slots_.size()) {
        const auto& slot = values_.slots_[id.id];
        if (slot.generation == values_.generation_) {
            value = &slot.value;
        }
    } else {
        const auto it = values_.sparseValues_.find(id.id);
        if (it != values_.sparseValues_.end()) {
            value = &it->second;
        }
    }
    if (value == nullptr) {
        return std::unexpected(
            IRExecutionContextError::UndefinedSSAValue
        );
    }

    if (value->type != id.type) {
        return std::unexpected(
            IRExecutionContextError::ValueTypeMismatch
        );
    }

    return value->bits;
}

IRExecutionContext::DefineValueResult
IRExecutionContext::defineValue(
    const IRValue& id,
    std::uint64_t  value
) {
    const IRValueStorage::RuntimeValue valueToStore{value, id.type};
    if (id.id < values_.slots_.size()) {
        auto& slot = values_.slots_[id.id];
        if (slot.generation == values_.generation_) {
            return std::unexpected(
                IRExecutionContextError::DuplicateSSAValue
            );
        }
        slot = {valueToStore, values_.generation_};
    } else if (!values_.sparseValues_.try_emplace(id.id, valueToStore).second) {
        return std::unexpected(
            IRExecutionContextError::DuplicateSSAValue
        );
    }

    return {};
}

}
}
