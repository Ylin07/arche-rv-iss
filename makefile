TARGET       ?= rviss
BUILD        ?= build
CC           ?= gcc
RISCV_PREFIX ?= riscv64-linux-gnu-
DEBUG        ?= 1

CFLAGS := -Wall -Wextra -std=gnu11 -Iinclude
ifeq ($(DEBUG),1)
    CFLAGS  += -O0 -g3 -DDEBUG -fsanitize=address,undefined
    LDFLAGS += -fsanitize=address,undefined
else
    CFLAGS  += -O3 -DNDEBUG -flto
    LDFLAGS += -O3 -flto
endif

SRCS := $(shell find src -type f -name '*.c')
OBJS := $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))

RV_GROUPS ?= rv64ui rv64um rv64ua rv64uc rv64mi rv64si
RV_ELFS   := $(patsubst test/riscv-tests/isa/%.S,$(BUILD)/tests/riscv/%.elf,\
                 $(foreach g,$(RV_GROUPS),$(wildcard test/riscv-tests/isa/$(g)/*.S)))
DEV_ELFS  := $(patsubst test/dev-tests/%.S,$(BUILD)/tests/dev/%.elf,\
                 $(wildcard test/dev-tests/*.S))

TEST_CFLAGS := -static -mcmodel=medany -nostdlib -nostartfiles -Wl,--no-warn-rwx-segments
RV_FLAGS    := $(TEST_CFLAGS) -march=rv64gc -mabi=lp64d -fvisibility=hidden \
               -Itest/riscv-tests/env -Itest/riscv-tests/isa/macros/scalar -Ttest/riscv-tests/env/link.ld
DEV_FLAGS   := $(TEST_CFLAGS) -march=rv64imac_zicsr -mabi=lp64 -Ttest/dev-tests/link.ld

FORMAT_FILES := $(shell find include src -type f \( -name '*.c' -o -name '*.h' \))

.PHONY: all clean run test test-riscv test-dev format format-check

all: $(BUILD)/$(TARGET)

$(BUILD)/$(TARGET): $(OBJS)
	@echo "[LD] $@"
	@$(CC) $(LDFLAGS) $^ -o $@

$(BUILD)/%.o: src/%.c
	@mkdir -p $(dir $@)
	@echo "[CC] $<"
	@$(CC) -MMD -MP $(CFLAGS) -c $< -o $@

$(BUILD)/tests/riscv/%.elf: test/riscv-tests/isa/%.S test/riscv-tests/env/link.ld
	@mkdir -p $(dir $@)
	@echo "[TEST-CC] $<"
	@$(RISCV_PREFIX)gcc $(RV_FLAGS) -MMD -MP $< -o $@

$(BUILD)/tests/dev/%.elf: test/dev-tests/%.S test/dev-tests/link.ld
	@mkdir -p $(dir $@)
	@echo "[TEST-CC] $<"
	@$(RISCV_PREFIX)gcc $(DEV_FLAGS) -MMD -MP $< -o $@

-include $(OBJS:.o=.d) $(RV_ELFS:.elf=.d) $(DEV_ELFS:.elf=.d)

define run_tests
	@passed=0; failed=0; for elf in $(1); do \
		tohost=$$(readelf -s $$elf | awk '$$8 == "tohost" { print "0x" $$2 }'); \
		if test -n "$$tohost" && ./$(BUILD)/$(TARGET) $$elf $$tohost; then \
			echo "[PASS] $$elf"; passed=$$((passed + 1)); \
		else echo "[FAIL] $$elf"; failed=$$((failed + 1)); fi; \
	done; echo "[test] PASS=$$passed FAIL=$$failed"; test $$failed -eq 0
endef

test: all $(RV_ELFS) $(DEV_ELFS)
	$(call run_tests,$(RV_ELFS) $(DEV_ELFS))

test-riscv: all $(RV_ELFS)
	$(call run_tests,$(RV_ELFS))

test-dev: all $(DEV_ELFS)
	$(call run_tests,$(DEV_ELFS))

run: all
	@./$(BUILD)/$(TARGET)

format:
	@clang-format -i $(FORMAT_FILES)

format-check:
	@clang-format --dry-run --Werror $(FORMAT_FILES)

clean:
	@rm -rf $(BUILD)
