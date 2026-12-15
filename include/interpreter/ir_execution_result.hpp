
#ifndef INTERPRETER_IR_EXECUTION_RESULT_HPP
#define INTERPRETER_IR_EXECUTION_RESULT_HPP

#include <cstdint>

namespace xmyrarm {
namespace interpreter {

enum class IRExecutionStatus : std::uint8_t {
    Continue,
    BlockCompleted,
    ControlTransfer,
    SystemEvent
};

struct IRExecutionResult {
    IRExecutionStatus status;
};

}
}

#endif
