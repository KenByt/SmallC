#include "allocator/linear_allocator.h"

#include <stdlib.h>

void init_lin_alloc(LinearAllocator* alloc, size_t size) {
    if (!alloc) return;

    alloc->block = malloc(size);
    alloc->capacity = alloc->block ? size : 0;
    alloc->cursor = 0;
}

void* lin_alloc(LinearAllocator* alloc, size_t size) {
    if (!alloc || !alloc->block) return NULL;
    if (alloc->cursor + size > alloc->capacity) return NULL;

    void* ptr = (char*)alloc->block + alloc->cursor;
    alloc->cursor += size;
    return ptr;
}

void free_lin_alloc(LinearAllocator* alloc) {
    if (!alloc) return;

    free(alloc->block);
    alloc->block = NULL;
    alloc->capacity = 0;
    alloc->cursor = 0;
}

