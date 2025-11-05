#include "ast.h"
#include "allocator/multi_arena_allocator.h"
#include "memory/vector.h"
#include "config.h"

#include <stdlib.h>
#include <string.h>

static inline struct ASTNode* ast_new(enum ASTExpressionType type, struct ASTContext* ctx) {
    // Allocates node in arena
    struct ASTNode* node = mgr_alloc(ctx->mem, sizeof(struct ASTNode));
    node->type = type;
    node->flags = 0;
    memset(&node->expr, 0, sizeof(node->expr));
    return node;
}

struct ASTNode* ast_make_literal(double value, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_LITERAL, ctx);
    node->expr.literal.value = value;
    return node;
}

struct ASTNode* ast_make_variable(const char* name, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_VARIABLE, ctx);
    node->expr.var.label = name;
    node->expr.var.addr = NULL;
    return node;
}

struct ASTNode* ast_make_operator(enum AST_BINARY_OPERATOR op,
                                  struct ASTNode* left,
                                  struct ASTNode* right,
                                  struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_OPERATOR, ctx);
    node->expr.op_expr.op = op;
    node->expr.op_expr.left = left;
    node->expr.op_expr.right = right;
    return node;
}

struct ASTNode* ast_make_assignment(struct ASTVariable* var, struct ASTNode* expr, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_ASSIGNMENT, ctx);
    struct ASTVariable** arr = mgr_alloc(ctx->mem, sizeof(struct ASTVariable*));
    arr[0] = var;
    node->expr.assign.vars = arr;
    node->expr.assign.var_count = 1;
    node->expr.assign.expr = expr;
    return node;
}

struct ASTNode* ast_make_if(struct ASTNode* cond,
                            struct ASTNode* yes,
                            struct ASTNode* no,
                            struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_IF, ctx);
    node->expr.if_stmt.condition = cond;
    vec_init(&node->expr.if_stmt.yes_branch, sizeof(struct ASTNode*));
    vec_init(&node->expr.if_stmt.no_branch, sizeof(struct ASTNode*));
    if (yes) vec_push(&node->expr.if_stmt.yes_branch, &yes);
    if (no)  vec_push(&node->expr.if_stmt.no_branch, &no);
    return node;
}

struct ASTNode* ast_make_call(struct ASTVariable* fn,
                              struct ASTNode** args,
                              size_t count,
                              struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_CALL, ctx);
    node->expr.call.function = fn;
    vec_init(&node->expr.call.args, sizeof(struct ASTNode*));
    for (size_t i = 0; i < count; i++) {
        struct ASTNode* a = args ? args[i] : NULL;
        if (a) vec_push(&node->expr.call.args, &a);
    }
    node->expr.call.arg_count = node->expr.call.args.count;
    return node;
}

struct ASTNode* ast_make_function(struct ASTVariable* name,
                                  struct ASTVariable** params,
                                  size_t param_count,
                                  struct ASTNode** body,
                                  size_t node_count,
                                  struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_FUNCTION_DEF, ctx);
    node->expr.func_def.name = name;
    node->expr.func_def.params = params;
    node->expr.func_def.param_count = param_count;
    vec_init(&node->expr.func_def.body, sizeof(struct ASTNode*));
    for (size_t i = 0; i < node_count; i++) {
        struct ASTNode* stmt = body ? body[i] : NULL;
        if (stmt) vec_push(&node->expr.func_def.body, &stmt);
    }
    return node;
}

struct ASTNode* ast_make_class(struct ASTVariable* name,
                        struct ASTVariable** fields, size_t field_count,
                        struct ASTNode** methods, size_t method_count,
                        struct ASTContext* ctx)
{
    struct ASTNode* node = ast_new(AST_EXPR_CLASS_DEF, ctx);

    struct ASTClassDef* def = &node->expr.class_def;
    def->name = name;
    vec_init(&def->fields, sizeof(struct ASTVariable*));
    for (size_t i = 0; i < field_count; i++) {
        struct ASTVariable* fld = fields[i];
        vec_push(&def->fields, &fld);
    }
    vec_init(&def->methods, sizeof(struct ASTNode*));
    for (size_t i = 0; i < method_count; i++) {
        struct ASTNode* m = methods[i];
        vec_push(&def->methods, &m);
    }
    return node;
}

struct ASTVariable** ast_make_variables(size_t n, struct ASTContext* ctx) {
    struct ASTVariable** vars = mgr_alloc(ctx->mem, n * sizeof(struct ASTVariable*));
    memset(vars, 0, n * sizeof(struct ASTVariable*));
    return vars;
}

struct ASTNode** ast_make_call_args(size_t n, struct ASTContext* ctx) {
    return mgr_alloc(ctx->mem, n * sizeof(struct ASTNode*));
}

// Helper functions

void* ast_ctx_alloc(struct ASTContext* ctx, size_t size) {
    return mgr_alloc(ctx->mem, size);
}

struct ASTVariable* ast_var(const char* name, struct ASTContext* ctx) {
    struct ASTVariable* var = ast_ctx_alloc(ctx, sizeof(struct ASTVariable)) ;
    var->label = name;
    var->addr = NULL;
    return var;
}

struct ASTNode* ast_call1(const char* fn_name, struct ASTNode* arg, struct ASTContext* ctx) {
    struct ASTNode** args = ast_make_call_args(1, ctx);
    args[0] = arg;
    return ast_make_call(ast_var(fn_name, ctx), args, 1, ctx);
}

struct ASTNode* ast_call2(const char* fn_name, struct ASTNode* arg1, struct ASTNode* arg2, struct ASTContext* ctx) {
    struct ASTNode** args = ast_make_call_args(2, ctx);
    args[0] = arg1;
    args[1] = arg2;
    return ast_make_call(ast_var(fn_name, ctx), args, 2, ctx);
}

struct ASTNode* ast_class(struct ASTContext* ctx,
                          const char* name,
                          struct ASTVariable** fields,
                          size_t field_count,
                          struct ASTNode** methods,
                          size_t method_count) {
    return ast_make_class(ast_var(name, ctx),
                          fields, field_count,
                          methods, method_count,
                          ctx);
}

// 1. Allocate and initialize a new empty class node
struct ASTNode* ast_class_new(struct ASTContext* ctx, const char* name) {
    struct ASTNode* node = ast_new(AST_EXPR_CLASS_DEF, ctx);
    struct ASTClassDef* def = &node->expr.class_def;

    def->name = ast_var(name, ctx);
    vec_init(&def->fields, sizeof(struct ASTVariable*));
    vec_init(&def->methods, sizeof(struct ASTNode*));

    return node;
}

void ast_class_add_field(struct ASTNode* class_node,
                         struct ASTVariable* field,
                         struct ASTContext* ctx)
{
    (void)ctx;
    struct ASTClassDef* def = &class_node->expr.class_def;
    vec_push(&def->fields, &field);
}

// END

void ast_free_ctx(struct ASTContext* ctx) {
    free_manager(ctx->mem);
}

void ast_free(struct ASTNode* node) {
    // No-op; nodes are arena-allocated and released via ast_free_ctx.
    (void)node;
}
