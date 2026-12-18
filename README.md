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
riscv64-unknown-elf-gcc -march=rv32im_zbb -mabi=ilp32 \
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

After building the interpreter, run all 18 course tests from the repository root. Use a RISC-V GNU cross-toolchain whose linker supports `--no-relax-gp`. [Course test suite](https://gitlab.com/iDang3r/riscv-interpreter-task)

| Group | Tests |
| --- | --- |
| `echo` | `test_echo` |
| `exit_code_argv` | `test_exit_code_argv` |
| `rv32i` | `test_add`, `test_sub` |
| `rv32im` | `test_div`, `test_mul` |
| `rv32imf` | `test_fadd`, `test_fdiv`, `test_fmul`, `test_fsub` |
| `rv32imf_zbb` | `test_andn`, `test_or`, `test_shift`, `test_xor` |
| `algo` | `quick_sort`, `sort`, `z_avl` |
| `rec` | `fib` |

```sh
(
    set -e
    interpreter="$PWD/build/xmyrarm"
    test -x "$interpreter"
    git submodule update --init --recursive
    make -C tests OBJ_DIR=obj/no-gp BIN_DIR=bin/no-gp \
        CC="${RISCV_CC:-riscv64-unknown-elf-gcc}" \
        AS="${RISCV_AS:-riscv64-unknown-elf-as}" \
        CFLAGS='-mabi=ilp32 -std=c99 -ffreestanding' \
        LDFLAGS='-mabi=ilp32 -nostartfiles -nostdlib -Wl,--no-relax-gp'

    passed=0
    failed=0
    for group in echo exit_code_argv rv32i rv32im rv32imf rv32imf_zbb algo rec; do
        for source in "tests/$group/"*.c; do
            name=${source##*/}
            name=${name%.c}
            if (
                cd "tests/bin/no-gp/$group" || exit 1
                if [ -f runner.sh ]; then
                    ./runner.sh "$interpreter"
                else
                    "$interpreter" "./$name"
                fi
            ); then
                printf 'PASS %s/%s\n' "$group" "$name"
                passed=$((passed + 1))
            else
                printf 'FAIL %s/%s\n' "$group" "$name"
                failed=$((failed + 1))
            fi
        done
    done
    printf '%d passed, %d failed\n' "$passed" "$failed"
    [ "$passed" -eq 18 ] && [ "$failed" -eq 0 ]
)
```

The loop invokes the submodule's runners for echo and argument passing and runs the other guest ELFs directly. The `--no-relax-gp` flag prevents GP-relative accesses in guests whose startup code leaves `gp` unset. To use a toolchain installed with the `riscv64-elf` prefix, export `RISCV_CC=riscv64-elf-gcc` and `RISCV_AS=riscv64-elf-as` before running the test commands.
