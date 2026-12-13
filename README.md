# Arche-RV-ISS

[![Language](https://img.shields.io/badge/C-gnu11-blue.svg)](#构建与运行)
[![ISA](https://img.shields.io/badge/ISA-RV64IMACSU%20%2B%20Sv39-brightgreen.svg)](#架构与特性)
[![Tests](https://img.shields.io/badge/tests-115%2F115%20passing-success.svg)](#测试)
[![OS](https://img.shields.io/badge/boots-xv6--riscv-orange.svg)](#启动-xv6-riscv)

一个从零手写、结构精简的 **C11 RISC-V 64 位指令集与系统模拟器**（单 hart），完整支持 **RV64IMACSU + Zicsr + Zifencei + Sv39** 与 QEMU `virt` 兼容外设栈，能够**不改一行源码直接启动原版 `mit-pdos/xv6-riscv` 进入交互式 Shell**。

```text
$ ./build/rviss /path/to/xv6-riscv/kernel/kernel --disk /path/to/xv6-riscv/fs.img

xv6 kernel is booting

init: starting sh
$ ls
```

---

## 核心特性

- **完整 RV64IMAC + 特权架构**：覆盖 `RV64I`、`M`、`A`、`C`（16 位压缩指令）、`Zicsr`、`Zifencei`，支持 `M/S/U` 三特权级、异常委托（`medeleg`/`mideleg`）、向量中断入口以及 `mstatus` 完整控制位（`UXL`/`SXL`、`MPRV`、`SUM`、`MXR`、`TVM`/`TW`/`TSR`）。
- **Sv39 虚拟内存（MMU）**：三级页表遍历、2 MiB / 1 GiB 大页（Superpage）对齐校验、硬件维护 A/D 位、2 字节粒度跨页取指与跨页非对齐 Load/Store。
- **QEMU `virt` 兼容外设栈**：统一 `(pa, len)` MMIO 总线 + DRAM 后端，内置 **CLINT**、**PLIC**、**UART 16550** 与 **VirtIO-blk (v2)**，三类中断（软中断、时钟中断、外部中断）全链路贯通。
- **零依赖原生加载器**：支持流式加载 **ELF64** 与原始 **BIN** 镜像，自动识别格式与入口地址。
- **高测试覆盖与工程规范**：通过 **115/115** 项自动化测试（官方 `riscv-tests` 111 项 + 自建 `dev-tests` 4 项），内置 `.clang-format` 与 ASan/UBSan 调试构建。

---

## 系统架构

```text
                       ┌──────────────────────────────────────┐
                       │          CPU Core (cpu.c)            │
                       │  RV64I · M · A · C · Zicsr · Trap    │
                       └──────────┬────────────────▲──────────┘
                         VA       │                │  MSIP / MTIP / MEIP / SEIP
                                  ▼                │
                       ┌──────────────────┐        │
                       │  Sv39 MMU (mmu.c)│        │
                       └──────────┬───────┘        │
                         PA       │                │
                                  ▼                │
                       ┌───────────────────────────┴──────────┐
                       │         MMIO Bus (bus.c)             │
                       └──┬──────┬──────┬──────────┬──────────┘
                          │      │      │          │
             ┌────────────┘      │      │          └────────────┐
             ▼                   ▼      ▼                       ▼
     ┌──────────────┐     ┌─────────┐ ┌─────────┐       ┌──────────────┐
     │ DRAM (128MB) │     │  CLINT  │ │  PLIC   │◀─IRQ──┤ UART 16550   │
     │ 0x8000_0000  │     │0x0200.. │ │0x0C00.. │◀─IRQ──┤ VirtIO-blk   │
     └──────────────┘     └─────────┘ └─────────┘       └──────────────┘
```

### 指令集与特权架构支持

| 模块 | 支持内容 | 状态 |
| :--- | :--- | :---: |
| **RV64I** | 完整 64 位整数与 `W` 字操作指令、`FENCE` | ✅ |
| **RV64M** | 乘除法与余数指令（含 128 位高位乘及溢出边界） | ✅ |
| **RV64A** | `LR.W/D`、`SC.W/D` 及全部 `AMO*.W/D` 原子操作 | ✅ |
| **RV64C** | 16 位压缩指令直接执行、`IALIGN=16`、跨页 32 位取指 | ✅ |
| **Zicsr / Zifencei** | `CSRRW/S/C[I]`、`FENCE.I` | ✅ |
| **Privileged ISA** | `M/S/U`、`ECALL`/`EBREAK`/`MRET`/`SRET`/`WFI`、`MISA`、`TVM`/`TW`/`TSR` | ✅ |
| **Sv39 MMU** | 三级页表、大页、A/D 位、`SUM`/`MXR`/`MPRV`、跨页访存 | ✅ |
| **RV64F / D** | 单/双精度浮点扩展（规划中，xv6 不依赖） | ⬜ |

### 物理地址映射（QEMU `virt`）

| 物理地址 | 大小 | 设备 | 中断号 | 说明 |
| :--- | :--- | :--- | :---: | :--- |
| `0x0200_0000` | 64 KiB | **CLINT** | `MSIP (3)` / `MTIP (7)` | 核内软件中断与 `mtime`/`mtimecmp` 定时器 |
| `0x0C00_0000` | 4 MiB | **PLIC** | `MEIP (11)` / `SEIP (9)` | 32 路平台级外部中断控制器（M/S 上下文） |
| `0x1000_0000` | 256 B | **UART 16550** | `IRQ 10` | 串口收发、非阻塞 `stdin` 轮询与收发中断 |
| `0x1000_1000` | 4 KiB | **VirtIO-blk (v2)** | `IRQ 1` | Virtqueue 扇区 DMA 读写，支持挂载 `fs.img` |
| `0x8000_0000` | 128 MiB | **DRAM** | — | 主存（ELF/BIN 加载目标区域） |

---

## 构建与运行

### 环境依赖
- **宿主机编译器**：`gcc`（支持 C11 / `gnu11`）
- **交叉工具链**（仅运行测试或编译 RISC-V 镜像时需要）：`riscv64-linux-gnu-gcc`、`readelf`

### 编译模拟器
```sh
make            # Debug 模式（-O0 -g3 -fsanitize=address,undefined）
make DEBUG=0    # Release 模式（-O3 -flto，运行 OS 推荐使用）
```

### 运行用法
```sh
# 1. 运行裸机程序（持续运行，Ctrl+C 退出）
./build/rviss <image.elf>

# 2. 挂载磁盘镜像运行操作系统（如 xv6-riscv）
./build/rviss <kernel.elf> --disk <fs.img>

# 3. 自动化测试模式（指定 tohost 地址与可选步数上限）
./build/rviss <test.elf> <tohost_addr> [max_steps]
```

### 启动 `xv6-riscv`
```sh
# 1. Release 模式编译 Arche-RV-ISS
make DEBUG=0 all

# 2. 编译原版 mit-pdos/xv6-riscv
git clone --depth 1 https://github.com/mit-pdos/xv6-riscv.git /tmp/xv6-riscv
make -C /tmp/xv6-riscv -j4 TOOLPREFIX=riscv64-linux-gnu- kernel/kernel fs.img

# 3. 启动进入 xv6 Shell
./build/rviss /tmp/xv6-riscv/kernel/kernel --disk /tmp/xv6-riscv/fs.img
```

---

## 测试

仓库内置官方 `riscv-tests` 子集与自建 `dev-tests` 外设测试套件，统一通过 `makefile` 编译为 `.elf` 并验证：

```sh
make test                              # 运行全部 115 项测试（riscv-tests + dev-tests）
make test-riscv                        # 仅运行 riscv-tests（111 项）
make test-dev                          # 仅运行 dev-tests（4 项）
make test-riscv RV_GROUPS="rv64uc rv64si"
make DEBUG=0 test                      # Release 模式全量测试
```

| 测试套件 | 分组 / 用例 | 结果 |
| :--- | :--- | :---: |
| **riscv-tests** | `rv64ui` (54) · `rv64um` (13) · `rv64ua` (19) · `rv64uc` (1) · `rv64mi` (17) · `rv64si` (7) | **111 / 111 ✅** |
| **dev-tests** | `uart` · `clint` · `plic` · `virtio` | **4 / 4 ✅** |
| **合计** | 全量 `make test`（ASan + UBSan 零报错） | **115 / 115 ✅** |

### 代码格式
```sh
make format        # 按 .clang-format 格式化 include/ 与 src/
make format-check  # CI 风格检查（--dry-run --Werror）
```

---

## 目录结构

```text
.
├── include/rv/          公共接口（cpu / csr / isa / mmu / mem / bus / dev / trap / loader）
├── src/
│   ├── core/            CPU 主循环、CSR、Sv39 MMU、Trap 机制
│   ├── dev/             CLINT、PLIC、UART 16550、VirtIO-blk
│   ├── isa/             RV64I、M、A、C 与系统指令实现
│   ├── mem/             MMIO 总线与 DRAM 后端
│   ├── platform/        ELF64 与原始 BIN 加载器
│   └── main.c           模拟器入口
├── test/
│   ├── riscv-tests/     官方 riscv-tests 子集（rv64ui/um/ua/uc/mi/si）
│   └── dev-tests/       外设与中断链路测试（uart / clint / plic / virtio）
├── .clang-format        C 代码格式规范
└── makefile             构建、测试与格式化入口
```

---

## 后续路线图

- [ ] **热路径性能优化**：为 Sv39 MMU 添加软件 TLB、优化 `mmu_fetch` 同页快路径、将 PLIC 升级为事件驱动，缩短 OS 启动时间
- [ ] **终端体验优化**：交互模式下支持 raw 终端模式与优雅退出
- [ ] **完整 RV64GC**：补齐 `RV64F` / `RV64D` 单双精度浮点扩展
- [ ] **更多系统支持**：扩展 `OpenSBI` + 最小 Linux 内核启动探索
