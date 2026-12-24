RV_ROOT   := test/riscv-tests
RV_GROUPS ?= rv64ui rv64um rv64ua rv64uc rv64uf rv64ud rv64mi rv64si
RV_ELFS   := $(patsubst $(RV_ROOT)/isa/%.S,$(BUILD)/tests/riscv/%.elf,\
                 $(foreach g,$(RV_GROUPS),$(wildcard $(RV_ROOT)/isa/$(g)/*.S)))

BENCH_ROOT   := test/benchmarks
BENCH_COMMON := $(BENCH_ROOT)/common
BENCH_NAMES  := coremark dhrystone
BENCH_ELFS   := $(patsubst %,$(BUILD)/tests/bench/%.elf,$(BENCH_NAMES))

DEV_ELFS  := $(patsubst test/dev-tests/%.S,$(BUILD)/tests/dev/%.elf,\
                 $(wildcard test/dev-tests/*.S))

RV_COMMON := -march=rv64gc -mabi=lp64d -static -mcmodel=medany -nostdlib -nostartfiles -Wl,--no-warn-rwx-segments
ISA_FLAGS := $(RV_COMMON) -fvisibility=hidden -I$(RV_ROOT)/env -I$(RV_ROOT)/isa/macros/scalar -T$(RV_ROOT)/env/link.ld
DEV_FLAGS := $(RV_COMMON) -Ttest/dev-tests/link.ld
BENCH_FLAGS := $(RV_COMMON) -O2 -fno-common -fno-builtin-printf -fno-tree-loop-distribute-patterns \
               -DNO_FP -DPREALLOCATE=1 -DHOST_DEBUG=0 \
               -I$(BENCH_COMMON) -I$(RV_ROOT) -T$(BENCH_COMMON)/test.ld

.PHONY: test test-riscv test-dev bench

$(BUILD)/tests/riscv/%.elf: $(RV_ROOT)/isa/%.S $(RV_ROOT)/env/link.ld
	@mkdir -p $(dir $@)
	@echo "[TEST-CC] $<"
	@$(RISCV_PREFIX)gcc $(ISA_FLAGS) -MMD -MP $< -o $@

$(BUILD)/tests/dev/%.elf: test/dev-tests/%.S test/dev-tests/link.ld
	@mkdir -p $(dir $@)
	@echo "[TEST-CC] $<"
	@$(RISCV_PREFIX)gcc $(DEV_FLAGS) -MMD -MP $< -o $@

$(BUILD)/tests/bench/dhrystone.elf: BENCH_EXTRA := -std=gnu99 -Wno-implicit-int -Wno-implicit-function-declaration
$(BUILD)/tests/bench/%.elf: $(BENCH_COMMON)/crt.S $(BENCH_COMMON)/syscalls.c $(BENCH_COMMON)/test.ld
	@mkdir -p $(dir $@)
	@echo "[BENCH-CC] $*"
	@$(RISCV_PREFIX)gcc $(BENCH_FLAGS) $(BENCH_EXTRA) -I$(BENCH_ROOT)/$* $(BENCH_COMMON)/crt.S $(BENCH_COMMON)/syscalls.c $(wildcard $(BENCH_ROOT)/$*/*.c) -o $@

-include $(RV_ELFS:.elf=.d) $(DEV_ELFS:.elf=.d)

define run_tests
	@passed=0; failed=0; for elf in $(1); do \
		tohost=$$(readelf -s $$elf | awk '$$8 == "tohost" { print "0x" $$2 }'); \
		if test -n "$$tohost" && $(BUILD)/$(TARGET) $$elf $$tohost; then \
			echo "[PASS] $$elf"; passed=$$((passed + 1)); \
		else echo "[FAIL] $$elf"; failed=$$((failed + 1)); fi; \
	done; echo "[test] PASS=$$passed FAIL=$$failed"; test $$failed -eq 0
endef

test:       all $(RV_ELFS) $(DEV_ELFS)
	$(call run_tests,$(RV_ELFS) $(DEV_ELFS))

test-riscv: all $(RV_ELFS)
	$(call run_tests,$(RV_ELFS))

test-dev:   all $(DEV_ELFS)
	$(call run_tests,$(DEV_ELFS))

bench: all $(BENCH_ELFS)
	@for elf in $(BENCH_ELFS); do \
		name=$$(basename $$elf .elf); \
		tohost=$$(readelf -s $$elf | awk '$$8 == "tohost" { print "0x" $$2 }'); \
		t0=$$(date +%s%N); \
		out=$$($(BUILD)/$(TARGET) $$elf $$tohost 2000000000) || { echo "[BENCH] $$name FAIL"; exit 1; }; \
		t1=$$(date +%s%N); \
		insts=$$(printf "%s\n" "$$out" | awk '/^minstret =/ { print $$3 }'); \
		awk -v n="$$name" -v i="$$insts" -v d=$$((t1 - t0)) 'BEGIN { printf "[BENCH] %-10s %10d insts   %.3fs   %6.2f MIPS\n", n, i, d/1e9, (i * 1000.0) / d }'; \
	done
