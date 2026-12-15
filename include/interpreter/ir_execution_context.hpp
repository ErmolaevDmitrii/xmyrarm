#ifndef INTERPRETER_IR_EXECUTION_CONTEXT
#define INTERPRETER_IR_EXECUTION_CONTEXT

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <unordered_map>
#include <vector>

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

class IRValueStorage {
private:
    friend class IRExecutionContext;
    friend struct IRValueStorageTestAccess;

    struct RuntimeValue {
        std::uint64_t bits{};
        IRType        type{};
    };

    struct Slot {
        RuntimeValue  value;
        std::uint32_t generation{};
    };

    std::vector<Slot> slots_;
    std::unordered_map<std::uint64_t, RuntimeValue> sparseValues_;
    std::uint32_t generation_ = 1;
};

class IRExecutionContext {
public:
    IRExecutionContext(
        CPUState&    cpuState,
        GuestMemory& memory
    ) : cpuState_   ( cpuState      ),
        memory_     ( memory        ),
        ownedValues_( std::in_place ),
        values_     ( *ownedValues_ )
    {}

    IRExecutionContext(
        CPUState&       cpuState,
        GuestMemory&    memory,
        IRValueStorage& values
    ) noexcept :
        cpuState_ ( cpuState ),
        memory_   ( memory   ),
        values_   ( values   )
    {}

    IRExecutionContext(const IRExecutionContext&) = delete;
    IRExecutionContext& operator=(const IRExecutionContext&) = delete;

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

    void beginBlock(std::size_t instructionCount = 0);

private:
    CPUState&       cpuState_;
    GuestMemory&    memory_;
    IRValueStorage& values_;
    std::optional<IRValueStorage> ownedValues_;
};

}
}

#endif
