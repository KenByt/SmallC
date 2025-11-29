#pragma once

#include <stddef.h>

#include "allocator/multi_arena_allocator.h"
#include "ast.h"
#include "config.h"
#include "memory/vector.h"

enum STORAGE_CLASS {
    HEAP,
    STACK,
    DATA
};

struct StackAddr {
    unsigned offset;
};

struct HeapAddr {
    unsigned offset;
};

struct DataAddr { // Address: index in the data section
    unsigned index;
};

union AddressTypes {
    struct StackAddr stack;
    struct HeapAddr heap;
    struct DataAddr data;
};

struct MemAddress {
    enum STORAGE_CLASS storage;
    union AddressTypes addr;
};

struct Symbol {
    struct ASTVariable* var; // link back
    struct MemAddress addr;
};

struct FunctionRef {
    const char* name;
    size_t index;
    size_t entry_offset; // enter at index + entry_offset
    size_t arrity;      // number of args
    struct ASTNode* definition; // NULL until resolved
    struct Vector* local_symbols; // Function-local symbol table (params + locals)
};

struct ForwardDecl {
    enum ASTExpressionType type;
    const char* name;
    struct ASTNode* node;
};

typedef struct Vector FunctionTable;

enum BindingMode { // BindingMode is only for SCOPES, use flags for when to push value, etc
    BIND_MODE_GLOBAL,
    BIND_MODE_FUNCTION_PARAM,
    BIND_MODE_FUNCTION_BODY,
    BIND_MODE_CLASS_FIELD,
    BIND_MODE_CONDITION,
};

struct BindFrame; // forward declaration

struct BindContext {
    struct Manager* mem;
    struct BindContext* parent; // lexical parent for chained lookup

    enum BindingMode mode;
    struct Vector* symbols;
    struct Vector* functions;
    struct Vector* forward_decls;

    const char* scope_label;
    
    // Data and heap are shared across contexts as a single address space
    size_t heap_cursor; // process-wide (addressable)
    size_t data_cursor; // program-wide (globals/static)

    // Stack is per-function frame and not globally addressable
    struct BindFrame* frame; // shared by all subcontexts within a function
};

struct BindFrame {
    size_t stack_cursor; // next local slot
    size_t frame_size;   // max used slots for alignment/codegen
};

struct BoundProgram {
    struct Manager mem;
    struct Vector functions;
    struct Vector symbols;
};

struct Symbol* lookup_sym(struct Vector* symtab, const char* label);
struct Symbol* lookup_sym_ctx(struct BindContext* ctx, const char* label);
struct FunctionRef* lookup_function(struct Vector* functions, const char* label);
void assign_address(struct MemAddress* addr, struct BindContext* ctx);
void bind_node(struct ASTNode* node, struct BindContext* ctx);
struct BoundProgram bind(ASTChain* nodes, struct ASTContext* ast_ctx);
