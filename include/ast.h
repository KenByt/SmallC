#pragma once

#include <string.h>
#include "memory/vector.h" // kept for other modules; not used for pure AST lists
#include "allocator/multi_arena_allocator.h"

// typedef unsigned int size_t;

// Simple contiguous containers for AST lists (no Vector usage for AST)
struct ASTNode; // forward decl for pointer members below
struct ASTNodes {
    struct ASTNode** items;
    size_t count;
};

struct ASTVariables {
    struct ASTVariable** items;
    size_t count;
};

struct ASTNode;
struct ASTVariable;
struct ASTFunctionDef;
struct ASTClassDef;
struct ASTContext;
struct MemAddress;
struct FunctionRef;
union ASTExpression;

// --- Types ---------------------------------------------------------------
// A flexible type representation to support primitives, named/user types,
// pointers, arrays, tuples, functions, and generic instances.
struct ASTType;

enum ASTTypeKind { // Primitives & helpers. Primitives only void, int, float
    AST_TYPE_VOID,
    AST_TYPE_INT,
    AST_TYPE_FLOAT,

    AST_TYPE_NAMED,             // user/declared type name, e.g. "Point"
    AST_TYPE_ARRAY,             // T[n]
    AST_TYPE_FUNCTION,          // (args...) -> ret

    AST_TYPE_GENERIC_PARAM,     // T, K, V
    AST_TYPE_GENERIC_INSTANCE,  // Point<T>, Map<K,V>
};

// Full type node. Fields are sparsely used depending on kind.
struct ASTType {
    enum ASTTypeKind kind;

    const char* name;     // For NAMED and GENERIC_PARAM

    // ARRAY
    struct ASTType* element;
    size_t array_len;


    // FUNCTION
    struct ASTType** args;
    size_t args_count;
    struct ASTType* ret;

    // GENERIC_INSTANCE
    struct ASTType* base;       // base named type
    struct ASTType** params;    // generic parameters
    size_t param_count;
};

enum AST_BINARY_OPERATOR { // assignment is semantically not an operator
    AST_ADD,
    AST_SUB,
    AST_MULT,
    AST_SHIFT_R,
    AST_SHIFT_L,
    AST_GT, // greater-than
};

enum ASTExpressionType {
    AST_EXPR_OPERATOR,
    AST_EXPR_ASSIGNMENT,
    AST_EXPR_IF,
    AST_EXPR_WHILE,
    AST_EXPR_FOR,
    AST_EXPR_CALL,
    AST_EXPR_FUNCTION_DEF,
    AST_EXPR_CLASS_DEF,
    AST_EXPR_VARIABLE,
    AST_EXPR_LITERAL
};

enum ASTFlags {
    AST_FLAG_NONE           = 0,
    AST_FLAG_RETURNS_VALUE  = 1 << 0, // Expression result is needed
    AST_FLAG_LVALUE         = 1 << 1, // Can appear on LHS of assignment
    AST_FLAG_CONST_CONTEXT  = 1 << 2, // Inside constant evaluation
    AST_FLAG_FORWARD_DECL   = 1 << 3, // Marks forward declaration nodes
};

// (removed legacy duplicate struct definitions)

struct ASTLiteral {
    double value;
};

struct ASTVariable {
    const char* label;
    struct ASTType* type;
    struct MemAddress* addr; // NULL before binding
};

struct ASTBinaryOp {
    enum AST_BINARY_OPERATOR op;
    struct ASTNode* left;       // single node body
    struct ASTNode* right;
};

struct ASTAssignment {
    struct ASTVariables* vars;          // variables on LHS (usually 1)
    struct ASTNode* expr;        // the value or tuple RHS
};

struct ASTIf {
    struct ASTNode* condition;
    struct ASTNodes* yes_branch;        // list of ASTNode*
    struct ASTNodes* no_branch;         // list of ASTNode*
};

struct ASTCall {
    struct ASTVariable* function;
    struct ASTNodes* args;              // list of ASTNode*
    struct FunctionRef* target;  // ← resolved during binding
};

struct ASTForLoop { // for (init; cond; incr) { body }
    struct ASTNode* init;           // often assignment; may be NULL
    struct ASTNode* condition;      // any expression yielding truthiness; may be NULL (treated as true)
    struct ASTNode* increment;      // expression executed after each body iteration; may be NULL
    struct ASTNodes* body;          // list of ASTNode*
};

struct ASTWhileLoop {
    struct ASTNode* condition;      // loop condition
    struct ASTNodes* body;          // list of ASTNode*
};

struct ASTFunctionDef {
    struct ASTVariable* name;
    struct ASTVariables* params;
    struct ASTType* return_type;
    
    struct ASTNodes* body;              // list of ASTNode*
};

struct ASTClassDef {
    struct ASTVariable* name;
    struct ASTVariables* fields;        // list of ASTVariable*
    struct ASTNodes* methods;           // list of ASTNode* (function defs)
};

union ASTExpression {
    struct ASTBinaryOp op_expr;
    struct ASTAssignment assign;
    struct ASTIf if_stmt;
    struct ASTWhileLoop while_loop;
    struct ASTForLoop for_loop;
    struct ASTCall call;
    struct ASTFunctionDef func_def;
    struct ASTClassDef class_def;
    struct ASTVariable var;
    struct ASTLiteral literal;
};

struct ASTNode {
    enum ASTExpressionType type;
    union ASTExpression expr;
    unsigned flags; // bitmask from ASTFlags
    struct ASTType* inferred_type; // computed during binding/type inference
};

typedef struct Vector ASTChain;  // Vector<ASTNode*>. Vector needed here because of later inserts (includes, etc).

struct ASTContext {
    Manager* mem;
};

// --- Type constructors (allocate within ASTContext manager) --------------
struct ASTType* ast_type_void(struct ASTContext* ctx);
struct ASTType* ast_type_int(struct ASTContext* ctx);
struct ASTType* ast_type_float(struct ASTContext* ctx);

struct ASTType* ast_type_named(struct ASTContext* ctx, const char* name);
struct ASTType* ast_type_generic_param(struct ASTContext* ctx, const char* name);
struct ASTType* ast_type_array(struct ASTContext* ctx, struct ASTType* element, size_t len);
struct ASTType* ast_type_function(struct ASTContext* ctx,
                           struct ASTType** args,
                           size_t args_count,
                           struct ASTType* ret);
struct ASTType* ast_type_generic_instance(struct ASTContext* ctx,
                                   struct ASTType* base,
                                   struct ASTType** params,
                                   size_t param_count);

union ASTPassable { // Expressions that can be passed to calls, ifs, .... all expr \ func def
    struct ASTBinaryOp op_expr;
    struct ASTAssignment assign;
    struct ASTIf if_stmt;
    struct ASTCall call;
    struct ASTVariable var;
    struct ASTLiteral literal;
};

static inline void mark_flag(struct ASTNode* node, enum ASTFlags flag) {
    node->flags |= flag;
}

static inline struct ASTNode* ast_new(enum ASTExpressionType type, struct ASTContext* ctx);

// --- Core AST builders ---
struct ASTNode* ast_make_literal(double value, struct ASTContext* ctx);
struct ASTNode* ast_make_int_literal(long value, struct ASTContext* ctx);
struct ASTNode* ast_make_float_literal(double value, struct ASTContext* ctx);
struct ASTNode* ast_make_bool_literal(int value, struct ASTContext* ctx);
struct ASTNode* ast_make_variable(const char* name, struct ASTContext* ctx);
struct ASTNode* ast_make_operator(enum AST_BINARY_OPERATOR op,
                                  struct ASTNode* left,
                                  struct ASTNode* right,
                                  struct ASTContext* ctx);
// LHS helper takes a single var and wraps it into vars[1]
struct ASTNode* ast_make_assignment(struct ASTVariable* var,
                                    struct ASTNode* expr,
                                    struct ASTContext* ctx);
struct ASTNode* ast_make_if(struct ASTNode* cond,
                            struct ASTNodes* yes,
                            struct ASTNodes* no,
                            struct ASTContext* ctx);
struct ASTNode* ast_make_while(struct ASTNode* cond,
                               struct ASTNodes* body,
                               struct ASTContext* ctx);
struct ASTNode* ast_make_for(struct ASTNode* init,
                             struct ASTNode* cond,
                             struct ASTNode* incr,
                             struct ASTNodes* body,
                             struct ASTContext* ctx);
struct ASTNode* ast_make_call(struct ASTVariable* fn,
                              struct ASTNodes* args,
                              struct ASTContext* ctx);
struct ASTNode* ast_make_function(struct ASTVariable* name,
                                  struct ASTVariables* params,
                                  struct ASTNodes* body,
                                  struct ASTContext* ctx);
struct ASTNode* ast_make_class(struct ASTVariable* name,
                               struct ASTVariables* fields,
                               struct ASTNodes* methods,
                               struct ASTContext* ctx);

void* ast_ctx_alloc(struct ASTContext* ctx, size_t size);
struct ASTVariables* ast_variables_new(size_t n, struct ASTContext* ctx);
struct ASTNodes* ast_nodes_new(size_t n, struct ASTContext* ctx);
struct ASTNodes* ast_nodes_empty(struct ASTContext* ctx);
struct ASTNodes* ast_nodes_push(struct ASTNodes* list,
                                struct ASTNode* node,
                                struct ASTContext* ctx);

struct ASTVariable* ast_var(const char* name, struct ASTContext* ctx);
struct ASTVariables* ast_vars_empty(struct ASTContext* ctx);
struct ASTVariables* ast_vars_push(struct ASTVariables* list,
                                   struct ASTVariable* var,
                                   struct ASTContext* ctx);
struct ASTNode* ast_call1(const char* fn_name, struct ASTNode* arg, struct ASTContext* ctx);
struct ASTNode* ast_call2(const char* fn_name,
                          struct ASTNode* arg1,
                          struct ASTNode* arg2,
                          struct ASTContext* ctx);

struct ASTNode* ast_class(struct ASTContext* ctx,
                          const char* name,
                          struct ASTVariables* fields,
                          struct ASTNodes* methods);
struct ASTNode* ast_class_new(struct ASTContext* ctx, const char* name);
void ast_class_add_field(struct ASTNode* class_node,
                         struct ASTVariable* field,
                         struct ASTContext* ctx);


void ast_free(struct ASTNode* node);
void ast_free_ctx(struct ASTContext* ctx);
