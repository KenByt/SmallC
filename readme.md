Linear Allocator (`include/allocator/linear_allocator.h`)
- `void init_lin_alloc(LinearAllocator* alloc, size_t size)` → returns nothing; parameters: `alloc` (allocator to initialize), `size` (arena capacity in bytes)
- `void* lin_alloc(LinearAllocator* alloc, size_t size)` → returns pointer to reserved block or `NULL`; parameters: `alloc`, `size` (bytes to reserve)
- `void free_lin_alloc(LinearAllocator* alloc)` → returns nothing; parameter: `alloc` (allocator to release)

Multi-Arena Allocator (`include/allocator/multi_arena_allocator.h`)
- `void init_manager(Manager* manager)` → returns nothing; parameter: `manager` (allocator manager instance)
- `void new_allocator(Manager* manager, size_t size)` → returns nothing; parameters: `manager`, `size` (bytes for new arena)
- `void* mgr_alloc(Manager* manager, size_t size)` → returns pointer to reserved block or `NULL`; parameters: `manager`, `size` (bytes requested)
- `void print_manager_state(const Manager* manager)` → returns nothing; parameter: `manager` (read-only view of manager)
- `void free_manager(Manager* manager)` → returns nothing; parameter: `manager` (manager to tear down)
- `extern const size_t DEFAULT_ALLOCATOR_COUNT` → exported constant indicating initial allocator slots
- `extern const size_t DEFAULT_ALLOCATOR_SIZE` → exported constant indicating default arena size in bytes

# TODO
- [ ] Binding.
- [ ] Implement bound syntax tree outputted by binding.
- [ ] Bytecode enums.
- [ ] Code generation.
    - Flag if return value needed or not (i.e if statement with assignment).
- [ ] Exception handling, optimization, etc...

- [ ] Resolve forward declarations after AST traversal.
    - Find all FUNCTION_DECLARED not FUNCTION_DEFINED (c.f binding.c)

# Binding

/*

Binding: Connects identifiers (like variables and function calls) to their definitions and addresses in memory or code.

Binding.c: feeds the code generator with appropriate memory addresses and semantics.

- Provide memory addresses for variables.
    Each variable name should be mapped to:
        - A storage class (stack, heap, global, register),
        - An address or index (stack offset, heap slot, register id).

- Provide indexes for instanciated functions and propagate to calls (map-> name and init place).
    Functions are also symbols, so the same system should handle:
        - assigning each function a unique index or label,
        - storing its entry address (offset in code),
        - and enabling calls via that mapping.

- Scope API.

- We move big literals (Arrays and Strings) into the DATA section.
- Function definitions should be done naturally.
*/
