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
    ASTVariables* vars = mgr_alloc(ctx->mem, sizeof(ASTVariables));
    vars->items = mgr_alloc(ctx->mem, sizeof(struct ASTVariable*));
    vars->items[0] = var;
    vars->count = 1;
    node->expr.assign.vars = vars;
    node->expr.assign.expr = expr;
    return node;
}

struct ASTNode* ast_make_if(struct ASTNode* cond,
                            ASTNodes* yes,
                            ASTNodes* no,
                            struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_IF, ctx);
    node->expr.if_stmt.condition = cond;
    node->expr.if_stmt.yes_branch = yes;
    node->expr.if_stmt.no_branch = no;
    return node;
}

struct ASTNode* ast_make_call(struct ASTVariable* fn,
                              ASTNodes* args,
                              struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_CALL, ctx);
    node->expr.call.function = fn;
    node->expr.call.args = args;
    return node;
}

struct ASTNode* ast_make_function(struct ASTVariable* name,
                                  ASTVariables* params,
                                  ASTNodes* body,
                                  struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_FUNCTION_DEF, ctx);
    node->expr.func_def.name = name;
    node->expr.func_def.params = params;
    node->expr.func_def.body = body;
    return node;
}

struct ASTNode* ast_make_class(struct ASTVariable* name,
                        ASTVariables* fields,
                        ASTNodes* methods,
                        struct ASTContext* ctx)
{
    struct ASTNode* node = ast_new(AST_EXPR_CLASS_DEF, ctx);

    struct ASTClassDef* def = &node->expr.class_def;
    def->name = name;
    def->fields = fields;
    def->methods = methods;
    return node;
}

ASTVariables* ast_variables_new(size_t n, struct ASTContext* ctx) {
    ASTVariables* v = mgr_alloc(ctx->mem, sizeof(ASTVariables));
    v->items = mgr_alloc(ctx->mem, n * sizeof(struct ASTVariable*));
    memset(v->items, 0, n * sizeof(struct ASTVariable*));
    v->count = n;
    return v;
}

ASTNodes* ast_nodes_new(size_t n, struct ASTContext* ctx) {
    ASTNodes* v = mgr_alloc(ctx->mem, sizeof(ASTNodes));
    v->items = mgr_alloc(ctx->mem, n * sizeof(struct ASTNode*));
    memset(v->items, 0, n * sizeof(struct ASTNode*));
    v->count = n;
    return v;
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
    ASTNodes* args = ast_nodes_new(1, ctx);
    args->items[0] = arg;
    return ast_make_call(ast_var(fn_name, ctx), args, ctx);
}

struct ASTNode* ast_call2(const char* fn_name, struct ASTNode* arg1, struct ASTNode* arg2, struct ASTContext* ctx) {
    ASTNodes* args = ast_nodes_new(2, ctx);
    args->items[0] = arg1;
    args->items[1] = arg2;
    return ast_make_call(ast_var(fn_name, ctx), args, ctx);
}

struct ASTNode* ast_class(struct ASTContext* ctx,
                          const char* name,
                          ASTVariables* fields,
                          ASTNodes* methods) {
    return ast_make_class(ast_var(name, ctx),
                          fields,
                          methods,
                          ctx);
}

// 1. Allocate and initialize a new empty class node
struct ASTNode* ast_class_new(struct ASTContext* ctx, const char* name) {
    struct ASTNode* node = ast_new(AST_EXPR_CLASS_DEF, ctx);
    struct ASTClassDef* def = &node->expr.class_def;

    def->name = ast_var(name, ctx);
    def->fields = mgr_alloc(ctx->mem, sizeof(ASTVariables));
    def->fields->items = NULL;
    def->fields->count = 0;
    def->methods = mgr_alloc(ctx->mem, sizeof(ASTNodes));
    def->methods->items = NULL;
    def->methods->count = 0;

    return node;
}

void ast_class_add_field(struct ASTNode* class_node,
                         struct ASTVariable* field,
                         struct ASTContext* ctx)
{
    (void)ctx;
    struct ASTClassDef* def = &class_node->expr.class_def;
    size_t old = def->fields->count;
    struct ASTVariable** arr = mgr_alloc(ctx->mem, (old + 1) * sizeof(struct ASTVariable*));
    for (size_t i = 0; i < old; i++) arr[i] = def->fields->items ? def->fields->items[i] : NULL;
    arr[old] = field;
    def->fields->items = arr;
    def->fields->count = old + 1;
}

// END

void ast_free_ctx(struct ASTContext* ctx) {
    free_manager(ctx->mem);
}

void ast_free(struct ASTNode* node) {
    // No-op; nodes are arena-allocated and released via ast_free_ctx.
    (void)node;
}
