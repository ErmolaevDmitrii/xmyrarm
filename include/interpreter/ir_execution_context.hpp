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
    SSAValueTypeMismatch
};

using IRValueId = std::uint64_t;

struct RuntimeValue {
    std::uint64_t bits;
    IRType type;
};

class IRExecutionContext {
public:
    IRExecutionContext(
        CPUState&    cpuState,
        GuestMemory& memory
    ) noexcept;

    [[nodiscard]]
    CPUState& cpuState() noexcept;

    [[nodiscard]]
    const CPUState& cpuState() const noexcept;

    [[nodiscard]]
    GuestMemory& memory() noexcept;

    using GetValueResult = std::expected<
        std::uint64_t,
        IRExecutionContextError
    >;

    // Returns SSAValueTypeMismatch when the stored type differs from value.type.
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
