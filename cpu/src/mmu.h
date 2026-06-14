#pragma once
#include <utils/base.h>

typedef struct {
    uint32_t segment_max_size;
} MMU;

extern MMU mmu;
