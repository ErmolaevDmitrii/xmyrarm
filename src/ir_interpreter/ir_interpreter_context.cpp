
#include "interpreter/ir_execution_context.hpp"

namespace xmyrarm {
namespace interpreter {

IRExecutionContext::GetValueResult
IRExecutionContext::getValue(
    const IRValue& id
) const {
    const auto it = values_.find(id.id);

    if (it == values_.end()) {
        return std::unexpected(
            IRExecutionContextError::UndefinedSSAValue
        );
    }

    if (it->second.type != id.type) {
        return std::unexpected(
            IRExecutionContextError::ValueTypeMismatch
        );
    }

    return it->second.bits;
}

IRExecutionContext::DefineValueResult
IRExecutionContext::defineValue(
    const IRValue& id,
    std::uint64_t  value
) {
    const auto [it, inserted] = values_.emplace(
        id.id,
        RuntimeValue {
            .bits = value,
            .type = id.type
        }
    );

    if (!inserted) {
        return std::unexpected(
            IRExecutionContextError::DuplicateSSAValue
        );
    }

    return {};
}

}
}
