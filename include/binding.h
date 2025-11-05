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

struct BindContext {
    struct Manager* mem;
    enum BindingMode mode;
    struct Vector* symbols;
    struct Vector* functions;
    struct Vector* forward_decls;

    const char* scope_label;

    size_t heap_cursor;
    size_t stack_cursor;
    size_t data_cursor;
};

struct BoundProgram {
    struct Manager mem;
    struct Vector functions;
    struct Vector symbols;
};

struct Symbol* lookup_sym(struct Vector* symtab, const char* label);
struct FunctionRef* lookup_function(struct Vector* functions, const char* label);
void assign_address(struct MemAddress* addr, struct BindContext* ctx);
void bind_node(struct ASTNode* node, struct BindContext* ctx);
struct BoundProgram bind(ASTChain* nodes, struct ASTContext* ast_ctx);
