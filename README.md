# xmyrarm

xmyrarm runs 32-bit RISC-V ELF executables on Apple Silicon macOS. It interprets lifted IR by default. JIT mode translates the same IR into AArch64 machine code. Each executor is bound to one guest address space and caches blocks by guest program counter. Both modes assume immutable guest code.

## Architecture

`RV32BlockLifter` builds blocks for either mode. Branches, jumps, and `ecall` end a block. If a later instruction cannot be fetched, decoded, or lifted, the valid prefix runs first and the error is reported when execution reaches that instruction.

### Translation pipeline (JIT)

```mermaid
flowchart TD
    ELF["RISC-V ELF"] --> Parser

    subgraph ELFNS["xmyrarm::elf"]
        Parser["ELFParser"] --> Image["ELFImage"]
    end
    Image --> Main["main()"]
    Main --> Engine
    Main -->|loads segments and stack| Memory
    Main -->|sets entry PC and registers| CPU

    subgraph Runtime["xmyrarm::runtime"]
        Engine["ExecutionEngine"]
        Memory["GuestMemory"]
        Frontend["RV32BlockLifter"]
        JITExecutor["JITBlockExecutor"]
        Cache["TranslationCache"]
        Translator["Translator"]
        Block["TranslationBlock"]
        Syscalls["SyscallHandler"]
    end

    subgraph RISCV["xmyrarm::riscv"]
        CPU["RV32IM_ZbbCPUState"]
        Decoder["RV32IM_ZbbDecoder"] --> Instruction["RV32IM_ZbbInstruction"]
        Instruction --> Lifter["RV32IM_ZbbIRLifter"]
    end

    subgraph IRLifterNS["xmyrarm::ir::ir_lifter"]
        Builder["IRBlockBuilder"]
    end

    subgraph IRNS["xmyrarm::ir"]
        IR["IRBasicBlock"]
    end

    subgraph ARM["xmyrarm::arm64"]
        Selector["ARM64InstructionSelector"] --> MIR["ARM64MachineIRBlock"]
        MIR --> Passes["ARM64MachineIRPassManager"] --> Encoder["ARM64Encoder"]
    end

    subgraph Mac["xmyrarm::macos"]
        Allocator["MacOSMemoryAllocator"]
    end

    Engine --> JITExecutor
    JITExecutor -->|looks up guest PC| Cache
    JITExecutor -->|cache miss| Translator
    Translator --> Frontend
    Frontend -->|fetches instructions| Memory
    Memory -->|instruction bytes| Decoder
    Lifter --> Builder --> IR --> Selector
    Encoder -->|machine code| Allocator
    Allocator -->|code entry| Block
    Block -->|cached by guest PC| Cache
    JITExecutor -->|executes| Block
    Block <--> CPU
    Block <--> Memory
    Engine -->|ECALL| Syscalls
```

The pass manager runs `ARM64MemoryLoweringPass`, `ARM64BlockExitLoweringPass`, `ARM64RegisterAllocationPass`, and `ARM64VerifyEncodablePass` in that order. The allocator uses `ARM64RegisterLivenessPass` to reuse host registers as virtual registers expire. If too many values are live at once, the translator retries with a shorter block.

### Interpretation pipeline (default)

```mermaid
flowchart TD
    ELF["RISC-V ELF"] --> Parser

    subgraph ELFNS["xmyrarm::elf"]
        Parser["ELFParser"] --> Image["ELFImage"]
    end
    Image --> Main["main()"]
    Main --> Engine
    Main -->|loads segments and stack| Memory
    Main -->|sets entry PC and registers| CPU

    subgraph Runtime["xmyrarm::runtime"]
        Engine["ExecutionEngine"]
        Memory["GuestMemory"]
        Frontend["RV32BlockLifter"]
        Executor["InterpreterBlockExecutor"]
        Cache["IR block cache"]
        Syscalls["SyscallHandler"]
    end

    subgraph RISCV["xmyrarm::riscv"]
        CPU["RV32IM_ZbbCPUState"]
        Decoder["RV32IM_ZbbDecoder"] --> Instruction["RV32IM_ZbbInstruction"]
        Instruction --> Lifter["RV32IM_ZbbIRLifter"]
    end

    subgraph IRLifterNS["xmyrarm::ir::ir_lifter"]
        Builder["IRBlockBuilder"]
    end

    subgraph IRNS["xmyrarm::ir"]
        IR["IRBasicBlock"]
    end

    subgraph InterpreterNS["xmyrarm::interpreter"]
        Interpreter["IRInterpreter"]
        Context["IRExecutionContext"]
    end

    Engine --> Executor
    Executor -->|looks up guest PC| Cache
    Executor -->|cache miss| Frontend
    Frontend -->|fetches instructions| Memory
    Memory -->|instruction bytes| Decoder
    Lifter --> Builder --> IR
    IR -->|cached by guest PC| Cache
    Cache -->|provides IR block| Executor
    Executor -->|executes IR block| Interpreter
    Interpreter -->|reads and writes guest state| Context
    Context <--> CPU
    Context <--> Memory
    Engine -->|ECALL| Syscalls
```

The interpreter executes the cached IR directly. Each block runs with the current guest registers and memory, and its temporary IR values are cleared between executions.

## Building

Requires Apple Silicon macOS, CMake 3.20+, Git, and a C++23 toolchain with `std::expected`. CMake fetches ELFIO 3.12 for ELF parsing.

```sh
git clone --recurse-submodules https://github.com/ErmolaevDmitrii/xmyrarm.git
cd xmyrarm
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

## Usage

Interpreter mode is the default. Use `--mode=interpreter` to select it explicitly or `--mode=jit` to select translation.

```sh
# Interpreter mode (default)
./build/xmyrarm path/to/guest.elf [arguments...]

# Interpreter mode (explicit)
./build/xmyrarm --mode=interpreter path/to/guest.elf [arguments...]

# Translation mode (JIT)
./build/xmyrarm --mode=jit path/to/guest.elf [arguments...]
```

Put the mode option before the ELF path. Use `--` before a path that starts with `--`. The guest receives the ELF path and any following arguments on its initial stack. The host process returns the low eight bits of the guest exit status.

### Example

Save this as `exit42.S`.

```asm
.section .text
.global _start

_start:
    li a0, 42
    li a7, 93
    ecall
```

```sh
riscv64-elf-gcc -march=rv32im_zbb -mabi=ilp32 \
    -nostdlib -static -Wl,--no-relax -Wl,-e,_start \
    exit42.S -o exit42.elf

./build/xmyrarm exit42.elf
echo $?
```

The expected exit status is `42`.

## Guest compatibility

### Supported instructions

| Group | Instructions |
| --- | --- |
| RV32I arithmetic and logic | `lui`, `add`, `sub`, `addi`, `slt`, `sltu`, `slti`, `sltiu`, `and`, `andi`, `or`, `ori`, `xor`, `xori`, `sll`, `slli`, `srl`, `srli`, `sra`, `srai` |
| RV32I loads and stores | `lb`, `lbu`, `lh`, `lhu`, `lw`, `sb`, `sh`, `sw` |
| RV32I control flow and system | `beq`, `bne`, `blt`, `bltu`, `bge`, `bgeu`, `jal`, `jalr`, `ecall` |
| RV32M | `mul`, `mulh`, `mulhsu`, `mulhu`, `div`, `divu`, `rem`, `remu` |
| RV32 Zbb | `andn`, `orn`, `xnor`, `clz`, `ctz`, `cpop`, `min`, `minu`, `max`, `maxu`, `sext.b`, `sext.h`, `zext.h`, `rol`, `ror`, `rori`, `orc.b`, `rev8` |
| RV32 Zicsr (interpreter only) | `csrrw`, `csrrs`, `csrrc`, `csrrwi`, `csrrsi`, `csrrci` |

- The interpreter supports CSR access to `fflags` (`0x001`), `frm` (`0x002`), and `fcsr` (`0x003`).
- `auipc`, `fence`, and `ebreak` decode successfully, then fail during lifting.
- Both modes fetch 4-byte instructions at 4-byte-aligned guest PCs. Compressed instructions, RV64 instructions, `fence.i`, and the floating-point and vector extensions are unsupported.
- A decode or lift failure stops execution at the reported guest PC. Check the disassembly when an ELF built with `-march=rv32im_zbb` fails. The toolchain can still emit `auipc`.

### ELF and syscalls

The ELF loader accepts little-endian, statically linked RISC-V ELF32 executables (`ET_EXEC`). Dynamic linking and PIE are unsupported. Run trusted guest binaries only.

| Syscall | Number | Scope |
| --- | ---: | --- |
| `read` | 63 | Standard input |
| `write` | 64 | Standard output and standard error |
| `exit` | 93 | Program termination |

Other syscall numbers return `-ENOSYS`.

## Testing

The [RISC-V interpreter task suite](https://gitlab.com/iDang3r/riscv-interpreter-task) is a Git submodule under `tests/`. After building xmyrarm, run these commands from the repository root with the `riscv64-elf` cross-toolchain.

```sh
git submodule update --init --recursive
make -C tests CC=riscv64-elf-gcc AS=riscv64-elf-as \
    CFLAGS='-mabi=ilp32 -std=c99 -ffreestanding'

(
    for mode in interpreter jit; do
        for elf in tests/bin/rv32i/test_* tests/bin/rv32im/test_* tests/bin/rv32imf_zbb/test_*; do
            ./build/xmyrarm --mode="$mode" "$elf" || exit 1
            printf 'PASS %s %s\n' "$mode" "$elf"
        done
    done
)
```

The pinned submodule's `make test` recipe has a shell syntax error. The loop runs the integer tests directly and skips the floating-point tests in `rv32imf/`. Omit the `CC` and `AS` overrides if your tools use the Makefile's default `riscv64-unknown-elf` prefix.
