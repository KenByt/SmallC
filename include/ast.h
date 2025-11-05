#pragma once

#include <string.h>
#include "memory/vector.h"
#include "allocator/multi_arena_allocator.h"

// typedef unsigned int size_t;

enum AST_BINARY_OPERATOR {
    AST_ADD,
    AST_SUB,
    AST_MULT,
    AST_SHIFT_R,
    AST_SHIFT_L
};

struct ASTLiteral {
    double value;
};

struct MemAddress; // defined in binding.c

struct ASTVariable {
    const char* label;
    struct MemAddress* addr; // NULL before binding
};

union ASTValue {
    struct ASTLiteral literal;
    struct ASTVariable var;
};

typedef struct Vector Body; // Vector<ASTNode*>

union ASTExpression;
struct ASTNode;
struct FunctionRef;

struct ASTBinaryOp {
    enum AST_BINARY_OPERATOR op;
    struct ASTNode* left;       // single node body
    struct ASTNode* right;
};

struct ASTAssignment {
    struct ASTVariable** vars;     // pointer to array of variable pointers
    size_t var_count;              // how many
    struct ASTNode* expr;     // the value or tuple RHS
};

struct ASTIf {
    struct ASTNode* condition;
    Body yes_branch;
    Body no_branch;
};

struct ASTCall {
    struct ASTVariable* function;
    struct ASTNode** args;
    size_t arg_count;

    struct FunctionRef* target;  // ← resolved during binding
};

struct ASTFunctionDef {
    struct ASTVariable* name;
    struct ASTVariable** params;
    size_t param_count;
    Body body;
};

struct ASTReturn {
    union ASTExpression* value;
};

struct ASTClassDef { // Stores memory together, resolves 
    struct ASTVariable* name;
    struct Vector fields;   // Vector<ASTVariable*>
    struct Vector methods;  // Vector<ASTFunctionDef*>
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

struct ASTNode {
    enum ASTExpressionType type;
    union ASTExpression expr;
    unsigned flags; // bitmask from ASTFlags
};

typedef struct Vector ASTChain;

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

struct ASTNode* ast_make_literal(double value, struct ASTContext* ctx);
struct ASTNode* ast_make_variable(const char* name, struct ASTContext* ctx);

struct ASTNode* ast_make_operator(enum AST_BINARY_OPERATOR op,
                                  struct ASTNode* left,
                                  struct ASTNode* right,
                                  struct ASTContext* ctx);

struct ASTNode* ast_make_assignment(struct ASTVariable** vars, size_t var_count,
                                    struct ASTNode* expr, struct ASTContext* ctx);

struct ASTNode* ast_make_if(struct ASTNode* cond,
                            Body yes,
                            Body no,
                            struct ASTContext* ctx);

struct ASTNode* ast_make_call(struct ASTVariable* fn,
                              struct ASTNode** args,
                              size_t count,
                              struct ASTContext* ctx);

struct ASTNode* ast_make_function(struct ASTVariable* name,
                                  struct ASTVariable** params,
                                  size_t param_count,
                                  Body body,
                                  struct ASTContext* ctx);

struct ASTNode* ast_make_class(struct ASTVariable* name, struct ASTContext* ctx);

void ast_free(struct ASTNode* node);
void ast_free_ctx(struct ASTContext* ctx);

void body_init(Body* b);               // vec_init(b, sizeof(struct ASTNode*))
void body_push(Body* b, struct ASTNode* n);
void body_free(Body* b);
