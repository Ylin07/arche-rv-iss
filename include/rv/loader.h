#pragma once

#include "rv/types.h"

// clang-format off
u64  bin_load(const char *path, u64 pa);
bool elf_load(const char *path, u64 *entry);
// clang-format on
