# Compiler Project

## Roadmap
- [X] Remove all mallocs in main as to be supported with shared manager from AST (binding is editing tree).
- [ ] Add for loop in AST.
- [ ] String interning.
- [ ] Type system for variables
- [X] Share offset counter among sub contexts. Also, propagate 

commit: clarified data management for heap/stack/data, packed raw ptr to nodes into ASTNodes

Would it make sense to share counters for offsets among the contexts? Resolution is still done locally so the subcontexts still have a use. Also, should I propagate symbols to subcontexts, while still keeping them separate so higher scopes access lower ones?

- [ ] Add helpers for all binding/AST steps.
  - [ ] Abstract out vector methods (vec_init, vec_push, ...).
  - [ ] Helper: Init Program struct.
  - [X] make_func, make_var, init_program
  - [X] Everything in AST has to be built with Program.mem
  - [X] Add return statement
  - [ ] In multi, unsafe_current_allocator doesn't have to be unsafe. can encapsulate error.
  - [X] Replace C errors with FATAL_ERR or ERR
  - [ ] Rules: class, func def does not return a value. not valid as a body where that flag is defined. raise fatal.

- [ ] In mgr_alloc, handle cursor == 0 by assigning an initial arena, then always use the last arena (cursor - 1) to allocate.
- [ ] Implement mgr_memset or remove.
- [ ] Complete symbol binding coverage for all planned AST nodes (loops, conditionals returning values, etc.).
- [ ] Check that BST is well-formed enough to feed codegen.

- [ ] Define bytecode enums and instruction formats to bridge into our VM.
- [ ] Implement code generation, including tracking when expressions must produce values (e.g., assignments used inside conditions).
- [ ] Add diagnostics for unresolved forward declarations after a full AST traversal.
- [ ] Explore optimization passes (pruning)




## Memory notes

Data section is global to BindingContext, static.
Stack is reset for every function call and offsets operate independently because it isn't ADDRESSABLE.
  We should keep track of the SIZE of the frame (total offset) so we can add alignment in codegen.
  Don't need info about contents.
Heap is process-wide, addressable.  

There is a shared frame between functions and the outside scope. Also, parent relationships.

## Overview
This repository contains the early infrastructure for a statically typed compiler written in C. The current focus is on building an abstract syntax tree (AST), binding identifiers to concrete storage locations, and managing compiler memory with arena allocators. A small driver program (`src/main.c`) manually assembles a sample program consisting of classes and functions to exercise the binder and illustrate how forward declarations are resolved.

The code base emphasizes clear separation between front-end data structures (AST nodes), semantic analysis (binding), and supporting utilities (allocators, dynamic arrays, debug logging). Even though parsing and code generation are still on the roadmap, the existing modules already provide a solid foundation for experimenting with language semantics and memory layout policies.

## Quick Start
- Build the project: `make`
- Run the demo driver: `./main`
- Clean generated artifacts: `make clean`

The executable constructs a toy program in memory, runs the binder on it, and prints verbose diagnostics that show how symbols, functions, and classes are resolved.

## Project Layout
```
.
|-- Makefile                    # Build rules (clang by default)
|-- include/
|   |-- allocator/              # Arena allocators exposed as headers
|   |-- ast.h                   # AST node definitions and helpers
|   |-- binding.h               # Binder interfaces and data structures
|   |-- config.h                # Global configuration, logging macros
|   `-- memory/                 # Generic containers (Vector)
|-- src/
|   |-- allocator/              # Allocator implementations
|   |-- ast.c                   # AST construction helpers
|   |-- binding.c               # Semantic binding pass
|   |-- memory/                 # Vector implementation
|   `-- main.c                  # Demo program that exercises the binder
|-- build/                      # Generated object files (created by make)
|-- main                        # Built executable (created by make)
`-- run.log                     # Optional runtime logs (if present)
```

## Architecture Overview
- **AST construction (`include/ast.h`, `src/ast.c`)** – Provides helper functions to create typed AST nodes for literals, variables, binary operations, assignments, control flow, functions, and classes. Bodies are represented as vectors of node pointers (`Body`).
- **Binding pass (`include/binding.h`, `src/binding.c`)** – Resolves identifiers to storage locations, tracks function definitions and forward declarations, and produces a `BoundProgram` consisting of symbol and function tables.
- **Memory management (`include/allocator`, `src/allocator`)** – Supplies both a linear allocator and a multi-arena manager used to carve out memory for compiler data structures during binding.
- **Utilities (`include/memory/vector.h`, `src/memory/vector.c`)** – Implements a generic dynamic array that underpins `Body`, function tables, symbol tables, and other collections.

## Compilation Pipeline Details

### Abstract Syntax Tree
- `ASTNode` carries a discriminated union (`ASTExpressionType`) that identifies the kind of node and stores the payload (`ASTExpression`).
- `Body` is an alias for `Vector` and holds pointers to child nodes, making it easy to build statement lists for functions, branches, and classes.
- Helper constructors (`ast_make_literal`, `ast_make_operator`, etc.) allocate nodes and initialize their fields. Flags (for example `AST_FLAG_FORWARD_DECL`) annotate nodes with semantic hints used later by the binder.
- Classes (`AST_CLASS_DEF`) maintain their own vectors of fields and methods, paving the way for member binding and future code generation.

### Binding Stage
- `bind(ASTProgram*)` walks every top-level node, using a `BindContext` to track scope, active symbol tables, and memory cursors for stack, heap, and data segments.
- Variables are wrapped in `Symbol` entries that record a `MemAddress` (storage class plus offset). Address assignment depends on the binding mode:
  - `BIND_MODE_GLOBAL` → data section
  - `BIND_MODE_FUNCTION_PARAM` / `BIND_MODE_CLASS_FIELD` → heap-style addresses (persistent)
  - `BIND_MODE_FUNCTION_BODY` → stack slots for locals and temporaries
- Functions are indexed in a `FunctionTable` as `FunctionRef` structures that store their name, arity, definition pointer, and (eventual) entry offset for code generation.
- Forward declarations are registered via `ForwardDecl` entries so that later definitions can reconcile them. The binder emits fatal errors if a declaration never resolves.
- Classes reuse the binding logic by creating a dedicated class context: fields receive addresses, and each method is processed with a nested function context.

### Bound Program Output
`bind` returns a `BoundProgram` containing the allocator manager (`Manager`) plus fully populated `functions` and `symbols` vectors. The demo driver prints the resulting function table so you can verify that declarations, definitions, and arities line up. A sample run looks like:

```text
$ ./main
[INFO] src/main.c:127: Program binding complete.
[INFO] src/main.c:128: Function count: 2
Function[0]: add (defined, arity=2)
Function[1]: main (defined, arity=0)
```

(Run with `DEBUG_LEVEL 4` in `config.h` to see the full verbose trace that includes scope creation, address assignment, and forward-declaration bookkeeping.)

## Memory Management Infrastructure
- **LinearAllocator** – Bump-pointer allocator that serves sequential allocation requests within a fixed-size arena. Ideal for short-lived structures that can be discarded wholesale.
- **Manager (multi-arena allocator)** – Manages a resizable array of linear arenas. When one arena fills, it provisions another of an appropriate size (`grow_size`). The binder uses `mgr_alloc` to allocate vectors and sub-context state without worrying about individual frees.
- Both allocators expose simple initialization and teardown routines, making it straightforward to integrate them into future compiler stages (for example, IR generation or register allocation).

## Logging and Configuration
- `include/config.h` centralizes build-time settings:
  - `DEBUG_LEVEL` controls how much logging the compiler emits (verbose info, info, warnings, errors).
  - `CFG_LINEAR_ALLOCATOR_DEFAULT_SIZE`, `MAX_FUNCTIONS`, and related constants define memory budgets.
  - `ASSERT`, `WARN`, `INFO`, and `FATAL_ERR` macros provide consistent diagnostics.
- Adjust these values to tune allocator sizes, toggle tracing, or harden safety checks.

## Extending the Compiler
1. **Add new AST constructs** – Define the node shape in `ast.h`, implement a constructor in `ast.c`, and create helper functions to build bodies or expressions.
2. **Teach the binder about the new construct** – Update `bind_node` in `src/binding.c` to handle the new `ASTExpressionType`, assign addresses or resolve references, and propagate flags as needed.
3. **Allocate supporting storage** – If the new feature requires additional per-scope data, extend `BindContext` and leverage the arena manager for memory.
4. **Expose tests or demos** – Modify `src/main.c` (or add new drivers) to cover the new behavior so that binder output remains easy to inspect.

As parsing and code generation are implemented, the same pattern will apply: introduce the representation, make the binder aware of it, then consume the bound structures in downstream stages.
