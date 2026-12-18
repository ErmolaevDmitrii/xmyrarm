# xmyrarm

xmyrarm runs statically linked 32-bit RISC-V ELF executables. This assessment branch builds a portable IR interpreter and supports all 26 single-precision RV32F instructions. The interpreter caches blocks by guest program counter and assumes immutable guest code.

## Architecture

`RV32BlockLifter` builds blocks for the interpreter. Branches, jumps, and `ecall` end a block. If a later instruction cannot be fetched, decoded, or lifted, the valid prefix runs first and the error is reported when execution reaches that instruction.

### Interpretation pipeline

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

Floating-point registers and IR values preserve the raw binary32 bits. The interpreter reads `frm` at execution time for dynamic rounding and accumulates exception flags in `fflags`. Guest memory allocates only mapped regions and checks their read, write, and execute permissions in software.

## Building

Requires a host with 8-bit bytes, CMake 3.20+, Git, and a C++23 compiler and standard library with `std::expected`. CMake fetches ELFIO 3.12. The interpreter implements binary32 arithmetic with standard C++ integer operations.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

## Usage

```sh
./build/xmyrarm path/to/guest.elf
```

You can explicitly pass `--mode=interpreter` before the ELF path. Use `--` before a path that starts with `--`. Multi-configuration generators place the executable under `build/Release`. On Windows, the executable is named `xmyrarm.exe`.

The guest receives the ELF path and following arguments on its initial stack. The host process returns the low eight bits of the guest exit status.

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
| RV32 Zicsr | `csrrw`, `csrrs`, `csrrc`, `csrrwi`, `csrrsi`, `csrrci` |
| RV32F memory and movement | `flw`, `fsw`, `fmv.x.w`, `fmv.w.x` |
| RV32F arithmetic and fused operations | `fadd.s`, `fsub.s`, `fmul.s`, `fdiv.s`, `fsqrt.s`, `fmadd.s`, `fmsub.s`, `fnmsub.s`, `fnmadd.s` |
| RV32F sign, comparison, and classification | `fsgnj.s`, `fsgnjn.s`, `fsgnjx.s`, `fmin.s`, `fmax.s`, `feq.s`, `flt.s`, `fle.s`, `fclass.s` |
| RV32F conversions | `fcvt.w.s`, `fcvt.wu.s`, `fcvt.s.w`, `fcvt.s.wu` |

- The interpreter supports CSR access to `fflags` (`0x001`), `frm` (`0x002`), and `fcsr` (`0x003`).
- `auipc`, `fence`, and `ebreak` decode successfully, then fail during lifting.
- The interpreter fetches 4-byte instructions at 4-byte-aligned guest PCs. Compressed instructions, RV64 instructions, `fence.i`, other floating-point formats, and vector extensions are unsupported.
- A decode or lift failure stops execution at the reported guest PC. Check the disassembly when an ELF built with `-march=rv32im_zbb` fails. The toolchain can still emit `auipc`.

### ELF and syscalls

The ELF loader accepts little-endian, statically linked RISC-V ELF32 executables (`ET_EXEC`). Dynamic linking and PIE are unsupported. Run trusted guest binaries only.

| Syscall | Number | Scope |
| --- | ---: | --- |
| `read` | 63 | Standard input |
| `write` | 64 | Standard output and standard error |
| `exit` | 93 | Program termination |

Other syscall numbers return `-ENOSYS`. Guest standard input and output use the host's standard streams and inherit their buffering and text-mode behavior.

## Testing

In a Git checkout, build and run the instruction tests from the submodule with the `riscv64-elf` cross-toolchain. [Course test suite](https://gitlab.com/iDang3r/riscv-interpreter-task)

```sh
git submodule update --init --recursive
make -C tests CC=riscv64-elf-gcc AS=riscv64-elf-as \
    CFLAGS='-mabi=ilp32 -std=c99 -ffreestanding'

for elf in tests/bin/rv32i/test_* tests/bin/rv32im/test_* \
           tests/bin/rv32imf/test_* tests/bin/rv32imf_zbb/test_*; do
    ./build/xmyrarm --mode=interpreter "$elf" || exit 1
    printf 'PASS %s\n' "$elf"
done
```

The pinned submodule's `make test` recipe has a shell syntax error. The loop runs the instruction tests directly. Omit the `CC` and `AS` overrides if your tools use the Makefile's default `riscv64-unknown-elf` prefix.
