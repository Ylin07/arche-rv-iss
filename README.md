# Arche-RV-ISS

基于 C 实现的 RISC-V 指令集模拟器。当前项目以 RV64 单 hart 解释执行为基础，目标是逐步支持运行 `xv6-riscv`。

## 已实现

### xv6 所需扩展的实现状态

标准 `xv6-riscv` 的目标配置为 `RV64GC`。结合 xv6 当前内核代码，项目优先实现了 RV64I、M、A、`Zicsr`、`Zifencei`、完整特权架构、Sv39 MMU 以及 QEMU `virt` 兼容外设栈；xv6 内核本身不依赖浮点和向量扩展。

#### RV64I 基础整数指令

| 指令 | 状态 |
| --- | :---: |
| `LUI` / `AUIPC` | ✅ |
| `JAL` / `JALR` | ✅ |
| `BEQ` / `BNE` / `BLT` / `BGE` | ✅ |
| `BLTU` / `BGEU` | ✅ |
| `LB` / `LH` / `LW` / `LD` | ✅ |
| `LBU` / `LHU` / `LWU` | ✅ |
| `SB` / `SH` / `SW` / `SD` | ✅ |
| `ADDI` / `SLTI` / `SLTIU` | ✅ |
| `XORI` / `ORI` / `ANDI` | ✅ |
| `SLLI` / `SRLI` / `SRAI` | ✅ |
| `ADD` / `SUB` / `SLT` / `SLTU` | ✅ |
| `XOR` / `OR` / `AND` | ✅ |
| `SLL` / `SRL` / `SRA` | ✅ |
| `FENCE` | ✅ |

#### RV64I `W` 指令

| 指令 | 状态 |
| --- | :---: |
| `ADDIW` | ✅ |
| `SLLIW` / `SRLIW` / `SRAIW` | ✅ |
| `ADDW` / `SUBW` | ✅ |
| `SLLW` / `SRLW` / `SRAW` | ✅ |

#### RV64M 乘除法扩展

| 指令 | 状态 |
| --- | :---: |
| `MUL` / `MULH` / `MULHSU` / `MULHU` | ✅ |
| `DIV` / `DIVU` / `REM` / `REMU` | ✅ |
| `MULW` | ✅ |
| `DIVW` / `DIVUW` / `REMW` / `REMUW` | ✅ |

#### RV64A 原子扩展

| 指令 | 状态 |
| --- | :---: |
| `LR.W` / `LR.D` | ✅ |
| `SC.W` / `SC.D` | ✅ |
| `AMOSWAP.W` / `AMOSWAP.D` | ✅ |
| `AMOADD.W` / `AMOADD.D` | ✅ |
| `AMOXOR.W` / `AMOXOR.D` | ✅ |
| `AMOAND.W` / `AMOAND.D` | ✅ |
| `AMOOR.W` / `AMOOR.D` | ✅ |
| `AMOMIN.W` / `AMOMIN.D` | ✅ |
| `AMOMAX.W` / `AMOMAX.D` | ✅ |
| `AMOMINU.W` / `AMOMINU.D` | ✅ |
| `AMOMAXU.W` / `AMOMAXU.D` | ✅ |

#### RV64C 压缩扩展

| 内容 | 状态 |
| --- | :---: |
| 16 位指令取指和长度判断 | ⬜ |
| 压缩整数运算和加载/存储 | ⬜ |
| 压缩分支和跳转 | ⬜ |
| 压缩栈操作 | ⬜ |

#### `Zicsr` CSR 扩展

| 指令 | 状态 |
| --- | :---: |
| `CSRRW` / `CSRRWI` | ✅ |
| `CSRRS` / `CSRRSI` | ✅ |
| `CSRRC` / `CSRRCI` | ✅ |

#### `Zifencei` 指令扩展

| 指令 | 状态 |
| --- | :---: |
| `FENCE.I` | ✅ |

当前模拟器没有独立的指令缓存模型，`FENCE.I` 按无副作用同步语义执行。

#### RISC-V 特权架构与 MMU

| 内容 | 状态 |
| --- | :---: |
| M/S/U 特权级状态与切换 | ✅ |
| `MRET` / `SRET` / `ECALL` / `EBREAK` / `WFI` | ✅ |
| 异常保存、恢复、委托与向量入口（`MTVEC` / `STVEC`） | ✅ |
| `MSTATUS` / `SSTATUS`（含 `UXL`/`SXL`、`MPRV`、`SUM`、`MXR`、`TVM`/`TW`/`TSR`） | ✅ |
| `MIE` / `SIE` / `MIP` / `SIP` 与 `MISA`（`RV64IMASU`） | ✅ |
| Sv39 三级页表、大页、硬件 A/D 位与跨页非对齐访存 | ✅ |
| `SATP` 与 `SFENCE.VMA`（含权限与 `TVM` 拦截） | ✅ |
| 软件、定时器与外部三类中断 | ✅ |

#### 平台总线、加载器与外设（对齐 QEMU `virt`）

| 组件 | 物理地址 / 说明 | 状态 |
| --- | --- | :---: |
| MMIO 总线与 DRAM 后端 | `0x8000_0000`（128 MiB），统一 `(pa, len)` 接口 | ✅ |
| ELF64 / 原始 BIN 加载器 | 流式加载，入口自动识别 `.elf` / `.bin` | ✅ |
| CLINT | `0x0200_0000`，`msip` / `mtimecmp` / `mtime` | ✅ |
| PLIC | `0x0C00_0000`，32 路外部中断，M/S 上下文 | ✅ |
| UART 16550 | `0x1000_0000`（IRQ 10），串口输出、非阻塞输入与中断 | ✅ |
| VirtIO-blk (v2) | `0x1000_1000`（IRQ 1），Virtqueue 扇区 DMA 读写与中断 | ✅ |

F、D、Q、V 以及 Zba/Zbb/Zbc/Zbs 不属于当前 xv6 运行目标的必需扩展，暂不列入第一阶段实现范围。

当前已支持的 ISA 配置为：

```text
RV64IMASU + Zicsr + Zifencei + Sv39
```

## 计划实现

- 命令行持续交互模式与 `--disk <fs.img>` 镜像挂载
- 启动单 hart `xv6-riscv` 进入交互 shell
- RV64C 压缩指令和 16 位取指
- MMU 软件 TLB 缓存与性能优化

## 构建、测试与格式化

```sh
make test                              # 运行全部测试（riscv-tests + dev-tests）
make test-riscv                        # 仅运行 riscv-tests（110 项）
make test-dev                          # 仅运行 dev-tests（4 项外设测试）
make test-riscv RV_GROUPS="rv64mi rv64si"
make DEBUG=0 test                      # Release (-O3 -flto) 模式运行测试
make format                            # 使用 .clang-format 格式化源码
make format-check                      # 检查代码格式
```

当前测试集（`rv64ui`、`rv64um`、`rv64ua`、`rv64mi`、`rv64si` 与 `dev-tests`）共 **114 项已全部通过**（`PASS=114 FAIL=0`）。

## 目录结构

```text
.
├── include/
│   └── rv/              公共 CPU、CSR、MMU、Bus、外设和 ISA 接口
├── src/
│   ├── core/            CPU、CSR、MMU (Sv39) 和 Trap
│   ├── dev/             CLINT、PLIC、UART 16550、VirtIO-blk
│   ├── isa/             RV64I、M、A 和系统指令实现
│   ├── mem/             MMIO 总线与 DRAM 后端
│   ├── platform/        ELF64 与原始 BIN 加载器
│   └── main.c           模拟器入口
├── test/
│   ├── riscv-tests/     本地自包含 riscv-tests 子集（rv64ui/um/ua/mi/si）
│   └── dev-tests/       UART、CLINT、PLIC、VirtIO-blk 外设测试
├── .clang-format        C 代码格式规范
├── makefile             构建、测试与格式化入口
└── README.md            项目说明和实现路线
```
