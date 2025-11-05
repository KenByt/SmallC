#pragma once

#include <stddef.h>

#include "allocator/linear_allocator.h"

extern const size_t DEFAULT_ALLOCATOR_COUNT;
extern const size_t DEFAULT_ALLOCATOR_SIZE;

typedef struct Manager {
    LinearAllocator* allocators;
    size_t capacity;
    size_t cursor;
} Manager;

void init_manager(Manager* manager);
void new_allocator(Manager* manager, size_t size);
void* mgr_alloc(Manager* manager, size_t size);
size_t manager_total_allocated_bytes(const Manager* manager);
size_t manager_total_used_bytes(const Manager* manager);
void debug_manager_state(const Manager* manager);
void free_manager(Manager* manager);

