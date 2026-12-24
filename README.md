<div align="center">

# Arche-RV-ISS

**A minimal, fast, pure-C11 RISC-V 64-bit full-system emulator**

[![C](https://img.shields.io/badge/C-gnu11-00599C?style=flat-square)](makefile)
[![ISA](https://img.shields.io/badge/ISA-RV64GC%20%2B%20Sv39-2ea44f?style=flat-square)](#features)
[![Tests](https://img.shields.io/badge/tests-138%2F138-2ea44f?style=flat-square)](#quick-start)
[![CoreMark](https://img.shields.io/badge/CoreMark-480%20MIPS-blue?style=flat-square)](#performance)
[![OS](https://img.shields.io/badge/boots-xv6--riscv-orange?style=flat-square)](#boot-xv6-riscv)

</div>

```text
$ ./build/release/rviss /path/to/xv6-riscv/kernel/kernel --disk /path/to/xv6-riscv/fs.img

xv6 kernel is booting

init: starting sh
$ ls
```

---

## Highlights

- **Boots Real OS**: Runs unmodified [`mit-pdos/xv6-riscv`](https://github.com/mit-pdos/xv6-riscv) straight to an interactive shell.
- **Fast Without a JIT**: Pure C11 interpreter reaching **~480 MIPS** on CoreMark and **~405 MIPS** on Dhrystone via a decoded basic-block cache, host-pointer Sv39 TLB, and event-driven batch execution.
- **Small & Self-Contained**: ~2.8K lines of readable C, zero external runtime dependencies, built for clarity and study.
- **Verified**: Passes **138/138** tests (`riscv-tests` `rv64ui/um/ua/uc/uf/ud/mi/si` + peripheral `dev-tests`).

## Features

| Category | Support |
| :--- | :--- |
| **ISA** | `RV64I` · `M` · `A` · `F` · `D` · `C` · `Zicsr` · `Zifencei` |
| **Privileged** | `M / S / U` modes · `Sstc` (`stimecmp`) · trap delegation · vectored traps · `mstatus` control bits |
| **Virtual Memory** | Sv39 3-level walk · 2 MiB / 1 GiB superpages · A/D bits · cross-page access |
| **Peripherals** | QEMU `virt`-compatible **CLINT** · **PLIC** · **UART 16550** · **VirtIO-blk v2** |
| **Loader** | Native ELF64 and raw binary images |

## Performance

Measured on Release builds (`-O3 -flto`) via `make bench`:

| Benchmark | Instructions | `gcc 14` (default) | `clang 19` |
| :--- | ---: | ---: | ---: |
| **CoreMark 1.0** (`500` iters) | `179,511,349` | `0.37s` (**~480 MIPS**) | `0.55s` (**~325 MIPS**) |
| **Dhrystone 2.1** (`250,000` runs) | `94,750,023` | `0.23s` (**~405 MIPS**) | `0.38s` (**~246 MIPS**) |

## Quick Start

Requires `gcc` or `clang` (`gnu11`). Running tests, benchmarks, or guest builds additionally requires `riscv64-linux-gnu-gcc` and `readelf`.

```sh
make                 # Build Release -> build/release/rviss (-O3 -flto)
make DEBUG=1         # Build Debug -> build/debug/rviss (ASan + UBSan)
make test            # Run 138 tests (riscv-tests + dev-tests)
make bench           # Run CoreMark + Dhrystone
```

```sh
./build/release/rviss <image.elf>                          # Bare-metal / OS
./build/release/rviss <kernel.elf> --disk <fs.img>         # OS with VirtIO disk
./build/release/rviss <test.elf> <tohost_addr> [max_steps] # Automated test mode
```

### Boot `xv6-riscv`

```sh
make all
git clone --depth 1 https://github.com/mit-pdos/xv6-riscv.git /tmp/xv6-riscv
make -C /tmp/xv6-riscv -j4 TOOLPREFIX=riscv64-linux-gnu- kernel/kernel fs.img
./build/release/rviss /tmp/xv6-riscv/kernel/kernel --disk /tmp/xv6-riscv/fs.img
```

## License

This project's own source code (`include/`, `src/`, `test/dev-tests/`) is licensed under the [MIT License](LICENSE).

Third-party code included in `test/` remains under its respective upstream license:

- `test/riscv-tests/`, `test/benchmarks/common/`, and `test/benchmarks/dhrystone/`: BSD-3-Clause — see [`test/riscv-tests/LICENSE`](test/riscv-tests/LICENSE) (`encoding.h`: BSD-3-Clause, Copyright 2023 RISC-V International).
- `test/benchmarks/coremark/`: Apache-2.0 and EEMBC CoreMark Acceptable Use Agreement — see [`test/benchmarks/coremark/LICENSE.md`](test/benchmarks/coremark/LICENSE.md).
