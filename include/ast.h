#pragma once

#include <string.h>
#include "memory/vector.h" // Vector, for Body/ASTChain
#include "allocator/multi_arena_allocator.h"

// typedef unsigned int size_t;

struct ASTNode;
struct ASTVariable;
struct ASTFunctionDef;
struct ASTClassDef;
struct ASTContext;
struct MemAddress;
struct FunctionRef;
union ASTExpression;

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

struct ASTNodes {
    struct ASTNode** nodes;
    size_t count;
};

struct ASTVariables {
    struct ASTVariable* vars;
    size_t count;
};

struct ASTLiteral {
    double value;
};

struct ASTVariable {
    const char* label;
    struct MemAddress* addr; // NULL before binding
};

struct ASTBinaryOp {
    enum AST_BINARY_OPERATOR op;
    struct ASTNode* left;       // single node body
    struct ASTNode* right;
};

struct ASTAssignment {
    struct ASTVariable** vars;   // array of variable pointers
    size_t var_count;            // number of variables on LHS (usually 1)
    struct ASTNode* expr;        // the value or tuple RHS
};

struct ASTIf {
    struct ASTNode* condition;
    struct Vector yes_branch;    // Vector<ASTNode*>
    struct Vector no_branch;     // Vector<ASTNode*>
};

struct ASTCall {
    struct ASTVariable* function;
    struct Vector args;          // Vector<ASTNode*>
    size_t arg_count;            // mirror of args.count for convenience
    struct FunctionRef* target;  // ← resolved during binding
};

struct ASTForLoop { // for (init; cond; incr) expr
    struct ASTAssignment ass;
    struct ASTBinaryOp* condition; // a > b
    struct ASTNode* increment;
    struct ASTNodes* nodes;
};

struct ASTWhileLoop { // an if statement with goto's after condition
    struct ASTIf if_statement;
    struct ASTNodes* nodes;
};

struct ASTFunctionDef {
    struct ASTVariable* name;
    struct ASTVariable** params;
    size_t param_count;
    struct Vector body;          // Vector<ASTNode*>
};

struct ASTClassDef {
    struct ASTVariable* name;
    struct Vector fields;        // Vector<ASTVariable*>
    struct Vector methods;       // Vector<ASTNode*> (function defs)
};

union ASTExpression {
    struct ASTBinaryOp op_expr;
    struct ASTAssignment assign;
    struct ASTIf if_stmt;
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
};

typedef struct Vector ASTChain;  // Vector<ASTNode*>
typedef struct Vector Body;      // Vector<ASTNode*>

struct ASTContext {
    Manager* mem;
};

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
                            struct ASTNode* yes,
                            struct ASTNode* no,
                            struct ASTContext* ctx);
struct ASTNode* ast_make_call(struct ASTVariable* fn,
                              struct ASTNode** args,
                              size_t count,
                              struct ASTContext* ctx);
struct ASTNode* ast_make_function(struct ASTVariable* name,
                                  struct ASTVariable** params,
                                  size_t param_count,
                                  struct ASTNode** body,
                                  size_t node_count,
                                  struct ASTContext* ctx);
struct ASTNode* ast_make_class(struct ASTVariable* name,
                               struct ASTVariable** fields,
                               size_t field_count,
                               struct ASTNode** methods,
                               size_t method_count,
                               struct ASTContext* ctx);

void* ast_ctx_alloc(struct ASTContext* ctx, size_t size);
struct ASTVariable** ast_make_variables(size_t n, struct ASTContext* ctx);
struct ASTNode** ast_make_call_args(size_t n, struct ASTContext* ctx);

struct ASTVariable* ast_var(const char* name, struct ASTContext* ctx);
struct ASTNode* ast_call1(const char* fn_name, struct ASTNode* arg, struct ASTContext* ctx);
struct ASTNode* ast_call2(const char* fn_name,
                          struct ASTNode* arg1,
                          struct ASTNode* arg2,
                          struct ASTContext* ctx);

struct ASTNode* ast_class(struct ASTContext* ctx,
                          const char* name,
                          struct ASTVariable** fields,
                          size_t field_count,
                          struct ASTNode** methods,
                          size_t method_count);
struct ASTNode* ast_class_new(struct ASTContext* ctx, const char* name);
void ast_class_add_field(struct ASTNode* class_node,
                         struct ASTVariable* field,
                         struct ASTContext* ctx);


void ast_free(struct ASTNode* node);
void ast_free_ctx(struct ASTContext* ctx);
