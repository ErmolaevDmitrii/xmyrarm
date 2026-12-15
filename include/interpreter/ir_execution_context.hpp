#ifndef INTERPRETER_IR_EXECUTION_CONTEXT
#define INTERPRETER_IR_EXECUTION_CONTEXT

#include <cstdint>
#include <expected>
#include <unordered_map>

#include "../ir/ir_instruction.hpp"
#include "../runtime/guest_memory.hpp"
#include "../cpu_state.hpp"

namespace xmyrarm {
namespace interpreter {

using xmyrarm::ir::IRType;
using xmyrarm::ir::IRValue;
using xmyrarm::runtime::GuestMemory;
using xmyrarm::CPUState;

enum class IRExecutionContextError : std::uint8_t {
    UndefinedSSAValue,
    DuplicateSSAValue,
    ValueTypeMismatch
};

class IRExecutionContext {
public:
    IRExecutionContext(
        CPUState&    cpuState,
        GuestMemory& memory
    ) : cpuState_( cpuState ),
        memory_  ( memory   )
    {}

    [[nodiscard]]
    CPUState& cpuState() noexcept {
        return cpuState_;
    }

    [[nodiscard]]
    const CPUState& cpuState() const noexcept {
        return cpuState_;
    }

    [[nodiscard]]
    GuestMemory& memory() noexcept {
        return memory_;
    }

    [[nodiscard]]
    const GuestMemory& memory() const noexcept {
        return memory_;
    }

    using GetValueResult = std::expected<
        std::uint64_t,
        IRExecutionContextError
    >;

    GetValueResult getValue(
        const IRValue& value
    ) const;

    using DefineValueResult = std::expected<
        void,
        IRExecutionContextError
    >;

    DefineValueResult defineValue(
        const IRValue& value,
        std::uint64_t  bits
    );

    void beginBlock() noexcept {
        values_.clear();
    }

private:
    struct RuntimeValue {
        std::uint64_t bits;
        IRType type;
    };

    using IRValueId = std::uint64_t;

    CPUState&    cpuState_;
    GuestMemory& memory_;

    std::unordered_map<
        IRValueId,
        RuntimeValue
    > values_;
};

}
}

#endif
