#include "allocator/multi_arena_allocator.h"
#include "config.h"

#include <stdio.h>
#include <stdlib.h>

const size_t DEFAULT_ALLOCATOR_COUNT = 1;
const size_t DEFAULT_ALLOCATOR_SIZE = CFG_LINEAR_ALLOCATOR_DEFAULT_SIZE;

static size_t next_capacity(size_t current) {
    return current == 0 ? DEFAULT_ALLOCATOR_COUNT : current * 2;
}

static size_t grow_size(size_t current, size_t requested) {
    size_t candidate = current ? 
    #if CFG_MANAGER_PACKING_MODE == 1
        current * 2
    #else 
        current + 512
    #endif

    : DEFAULT_ALLOCATOR_SIZE; // doubles
    if (candidate < requested) candidate = requested;
    return candidate;
}

void init_manager(Manager* manager) {
    if (!manager) return;

    manager->capacity = DEFAULT_ALLOCATOR_COUNT;
    manager->cursor = 0;
    manager->allocators = malloc(manager->capacity * sizeof(*manager->allocators));

    if (!manager->allocators) {
        perror("malloc failed");
        manager->capacity = 0;
    }
}

void free_manager(Manager* manager) {
    if (!manager) return;

    for (size_t i = 0; i < manager->cursor; i++) {
        free_lin_alloc(&manager->allocators[i]);
    }
    free(manager->allocators);
    manager->allocators = NULL;
    manager->cursor = 0;
    manager->capacity = 0;
}

void new_allocator(Manager* manager, size_t size) {
    if (!manager) return;

    if (manager->cursor == manager->capacity) {
        size_t new_capacity = next_capacity(manager->capacity);
        LinearAllocator* resized =
            realloc(manager->allocators, new_capacity * sizeof(*manager->allocators));
        if (!resized) {
            perror("realloc failed");
            return;
        }
        manager->allocators = resized;
        manager->capacity = new_capacity;
    }

    LinearAllocator* slot = &manager->allocators[manager->cursor];
    init_lin_alloc(slot, size);
    if (!slot->block) {
        perror("init_lin_alloc failed");
        return;
    }

    manager->cursor += 1;
}

void* mgr_alloc(Manager* manager, size_t size) {
    // debug_manager_state(manager);

    if (!manager || size == 0) return NULL;

    if (manager->cursor == 0) {
        size_t initial_size = size > DEFAULT_ALLOCATOR_SIZE ? size : DEFAULT_ALLOCATOR_SIZE;
        new_allocator(manager, initial_size);
        if (manager->cursor == 0) return NULL;
    }

    LinearAllocator* alloc = &manager->allocators[manager->cursor - 1];
    if (alloc->cursor + size > alloc->capacity) {
        size_t next_size = grow_size(alloc->capacity, size);
        new_allocator(manager, next_size);
        if (manager->cursor == 0) return NULL;
        alloc = &manager->allocators[manager->cursor - 1];
    }

    void* ptr = lin_alloc(alloc, size);
    if (!ptr) {
        new_allocator(manager, size);
        if (manager->cursor == 0) return NULL;
        alloc = &manager->allocators[manager->cursor - 1];
        ptr = lin_alloc(alloc, size);
    }

    return ptr;
}

size_t manager_total_allocated_bytes(const Manager* manager) {
    if (!manager) return 0;

    size_t total_bytes = 0;
    for (size_t i = 0; i < manager->cursor; i++) {
        total_bytes += manager->allocators[i].capacity;
    }

    return total_bytes;
}

size_t manager_total_used_bytes(const Manager* manager) {
    size_t used = 0;
    for (size_t i = 0; i < manager->cursor; i++) {
        used += manager->allocators[i].cursor;
    }
    return used;
}

void debug_manager_state(const Manager* manager) {
    if (!manager) return;

    printf("Manager: %zu allocators active (capacity %zu)\n", manager->cursor, manager->capacity);
    for (size_t i = 0; i < manager->cursor; i++) {
        const LinearAllocator* a = &manager->allocators[i];
        printf("  Allocator %zu: capacity=%zu bytes, used=%zu bytes\n", i, a->capacity, a->cursor);
    }
    printf("---------------------------------------------\n");
}
