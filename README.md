# xmyrarm

A JIT translator for 32-bit RISC-V (`rv32im_zbb`) ELF executables on Apple Silicon macOS.

Requires CMake 3.20+ and a C++23 compiler.

```sh
cmake -S . -B build
cmake --build build
./build/xmyrarm path/to/guest.elf
```
