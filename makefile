TARGET       ?= rviss
CC           ?= gcc
RISCV_PREFIX ?= riscv64-linux-gnu-
DEBUG        ?= 0

CFLAGS := -Wall -Wextra -std=gnu11 -Iinclude
ifeq ($(DEBUG),1)
    BUILD   ?= build/debug
    CFLAGS  += -O0 -g3 -DDEBUG -fsanitize=address,undefined
    LDFLAGS += -fsanitize=address,undefined
else
    BUILD   ?= build/release
    CFLAGS  += -O3 -DNDEBUG -flto
    LDFLAGS += -O3 -flto
endif

SRCS         := $(sort $(shell find src -type f -name '*.c'))
OBJS         := $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))
FORMAT_FILES := $(shell find include src -type f \( -name '*.c' -o -name '*.h' \))

.PHONY: all clean run format format-check

all: $(BUILD)/$(TARGET)

$(BUILD)/$(TARGET): $(OBJS)
	@echo "[LD] $@"
	@$(CC) $(LDFLAGS) $^ -lm -o $@

$(BUILD)/%.o: src/%.c
	@mkdir -p $(dir $@)
	@echo "[CC] $<"
	@$(CC) -MMD -MP $(CFLAGS) -c $< -o $@

-include $(OBJS:.o=.d)

include test/test.mk

run: all
	@$(BUILD)/$(TARGET)

format:
	@clang-format -i $(FORMAT_FILES)

format-check:
	@clang-format --dry-run --Werror $(FORMAT_FILES)

clean:
	@rm -rf build
