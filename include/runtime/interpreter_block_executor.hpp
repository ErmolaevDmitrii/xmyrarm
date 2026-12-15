#ifndef RUNTIME_INTERPRETER_BLOCK_EXECUTOR_HPP
#define RUNTIME_INTERPRETER_BLOCK_EXECUTOR_HPP

#include <cstdint>
#include <unordered_map>

#include "block_executor.hpp"
#include "rv32_block_lifter.hpp"
#include "../interpreter/ir_interpreter.hpp"

namespace xmyrarm {
namespace runtime {

class InterpreterBlockExecutor final : public BlockExecutor {
public:
    InterpreterBlockExecutor(
        RV32BlockLifter& blockLifter,
        GuestMemory&     memory
    ) noexcept :
        BlockExecutor ( memory      ),
        blockLifter_  ( blockLifter )
    {}

    [[nodiscard]]
    ExecutionResult step(CPUState& cpuState) override;

private:
    using IRBlockCache = std::unordered_map<
        std::uint64_t,
        interpreter::PreparedIRBlock
    >;

    RV32BlockLifter&            blockLifter_;
    interpreter::IRInterpreter  interpreter_;
    interpreter::IRValueStorage values_;
    IRBlockCache                cache_;
};

}
}

#endif
