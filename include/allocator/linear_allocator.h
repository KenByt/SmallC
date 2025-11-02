#pragma once

#include <stddef.h>

typedef struct LinearAllocator {
    void* block;
    size_t capacity;
    size_t cursor;
} LinearAllocator;

void init_lin_alloc(LinearAllocator* alloc, size_t size);
void* lin_alloc(LinearAllocator* alloc, size_t size);
void free_lin_alloc(LinearAllocator* alloc);

