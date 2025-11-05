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

// ---------------- Types (ASTType) ----------------
static inline struct ASTType* ast_type_new(struct ASTContext* ctx, enum ASTTypeKind kind) {
    struct ASTType* t = mgr_alloc(ctx->mem, sizeof(struct ASTType));
    memset(t, 0, sizeof(*t));
    t->kind = kind;
    return t;
}

struct ASTType* ast_type_void(struct ASTContext* ctx) {
    return ast_type_new(ctx, AST_TYPE_VOID);
}

struct ASTType* ast_type_int(struct ASTContext* ctx) {
    return ast_type_new(ctx, AST_TYPE_INT);
}

struct ASTType* ast_type_float(struct ASTContext* ctx) {
    return ast_type_new(ctx, AST_TYPE_FLOAT);
}

struct ASTType* ast_type_named(struct ASTContext* ctx, const char* name) {
    struct ASTType* t = ast_type_new(ctx, AST_TYPE_NAMED);
    t->name = name;
    return t;
}

struct ASTType* ast_type_generic_param(struct ASTContext* ctx, const char* name) {
    struct ASTType* t = ast_type_new(ctx, AST_TYPE_GENERIC_PARAM);
    t->name = name;
    return t;
}

struct ASTType* ast_type_array(struct ASTContext* ctx, struct ASTType* element, size_t len) {
    struct ASTType* t = ast_type_new(ctx, AST_TYPE_ARRAY);
    t->element = element;
    t->array_len = len;
    return t;
}

struct ASTType* ast_type_function(struct ASTContext* ctx,
                           struct ASTType** args,
                           size_t args_count,
                           struct ASTType* ret) {
    struct ASTType* t = ast_type_new(ctx, AST_TYPE_FUNCTION);
    if (args_count) {
        t->args = mgr_alloc(ctx->mem, args_count * sizeof(struct ASTType*));
        for (size_t i = 0; i < args_count; ++i) t->args[i] = args[i];
    }
    t->args_count = args_count;
    t->ret = ret;
    return t;
}

struct ASTType* ast_type_generic_instance(struct ASTContext* ctx,
                                   struct ASTType* base,
                                   struct ASTType** params,
                                   size_t param_count) {
    struct ASTType* t = ast_type_new(ctx, AST_TYPE_GENERIC_INSTANCE);
    t->base = base;
    if (param_count) {
        t->params = mgr_alloc(ctx->mem, param_count * sizeof(struct ASTType*));
        for (size_t i = 0; i < param_count; ++i) t->params[i] = params[i];
    }
    t->param_count = param_count;
    return t;
}

struct ASTNode* ast_make_literal(double value, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_LITERAL, ctx);
    node->expr.literal.value = value;
    // default numeric literal type is float (double in storage)
    node->inferred_type = ast_type_float(ctx);
    return node;
}

struct ASTNode* ast_make_int_literal(long value, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_LITERAL, ctx);
    node->expr.literal.value = (double)value;
    node->inferred_type = ast_type_int(ctx);
    return node;
}

struct ASTNode* ast_make_float_literal(double value, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_LITERAL, ctx);
    node->expr.literal.value = value;
    node->inferred_type = ast_type_float(ctx);
    return node;
}

struct ASTNode* ast_make_bool_literal(int value, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_LITERAL, ctx);
    node->expr.literal.value = value ? 1.0 : 0.0;
    // Represent booleans as int type in this AST
    node->inferred_type = ast_type_int(ctx);
    return node;
}

struct ASTNode* ast_make_variable(const char* name, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_VARIABLE, ctx);
    node->expr.var.label = name;
    node->expr.var.addr = NULL;
    node->expr.var.type = NULL;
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
    struct ASTVariables* vars = mgr_alloc(ctx->mem, sizeof(struct ASTVariables));
    vars->items = mgr_alloc(ctx->mem, sizeof(struct ASTVariable*));
    vars->items[0] = var;
    vars->count = 1;
    node->expr.assign.vars = vars;
    node->expr.assign.expr = expr;
    return node;
}

struct ASTNode* ast_make_if(struct ASTNode* cond,
                            struct ASTNodes* yes,
                            struct ASTNodes* no,
                            struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_IF, ctx);
    node->expr.if_stmt.condition = cond;
    node->expr.if_stmt.yes_branch = yes;
    node->expr.if_stmt.no_branch = no;
    return node;
}

struct ASTNode* ast_make_while(struct ASTNode* cond,
                               struct ASTNodes* body,
                               struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_WHILE, ctx);
    node->expr.while_loop.condition = cond;
    node->expr.while_loop.body = body;
    return node;
}

struct ASTNode* ast_make_for(struct ASTNode* init,
                             struct ASTNode* cond,
                             struct ASTNode* incr,
                             struct ASTNodes* body,
                             struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_FOR, ctx);
    node->expr.for_loop.init = init;
    node->expr.for_loop.condition = cond;
    node->expr.for_loop.increment = incr;
    node->expr.for_loop.body = body;
    return node;
}

struct ASTNode* ast_make_call(struct ASTVariable* fn,
                              struct ASTNodes* args,
                              struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_CALL, ctx);
    node->expr.call.function = fn;
    node->expr.call.args = args;
    return node;
}

struct ASTNode* ast_make_function(struct ASTVariable* name,
                                  struct ASTVariables* params,
                                  struct ASTNodes* body,
                                  struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_FUNCTION_DEF, ctx);
    node->expr.func_def.name = name;
    node->expr.func_def.params = params;
    node->expr.func_def.body = body;
    return node;
}

struct ASTNode* ast_make_class(struct ASTVariable* name,
                        struct ASTVariables* fields,
                        struct ASTNodes* methods,
                        struct ASTContext* ctx)
{
    struct ASTNode* node = ast_new(AST_EXPR_CLASS_DEF, ctx);

    struct ASTClassDef* def = &node->expr.class_def;
    def->name = name;
    def->fields = fields;
    def->methods = methods;
    return node;
}

struct ASTVariables* ast_variables_new(size_t n, struct ASTContext* ctx) {
    struct ASTVariables* v = mgr_alloc(ctx->mem, sizeof(struct ASTVariables));
    v->items = mgr_alloc(ctx->mem, n * sizeof(struct ASTVariable*));
    memset(v->items, 0, n * sizeof(struct ASTVariable*));
    v->count = n;
    return v;
}

struct ASTNodes* ast_nodes_new(size_t n, struct ASTContext* ctx) {
    struct ASTNodes* v = mgr_alloc(ctx->mem, sizeof(struct ASTNodes));
    v->items = mgr_alloc(ctx->mem, n * sizeof(struct ASTNode*));
    memset(v->items, 0, n * sizeof(struct ASTNode*));
    v->count = n;
    return v;
}

struct ASTNodes* ast_nodes_empty(struct ASTContext* ctx) {
    struct ASTNodes* v = mgr_alloc(ctx->mem, sizeof(struct ASTNodes));
    v->items = NULL;
    v->count = 0;
    return v;
}

struct ASTNodes* ast_nodes_push(struct ASTNodes* list,
                                struct ASTNode* node,
                                struct ASTContext* ctx) {
    if (!list) list = ast_nodes_empty(ctx);
    size_t old = list->count;
    struct ASTNode** arr = mgr_alloc(ctx->mem, (old + 1) * sizeof(struct ASTNode*));
    for (size_t i = 0; i < old; ++i) arr[i] = list->items ? list->items[i] : NULL;
    arr[old] = node;
    list->items = arr;
    list->count = old + 1;
    return list;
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

struct ASTVariables* ast_vars_empty(struct ASTContext* ctx) {
    struct ASTVariables* v = mgr_alloc(ctx->mem, sizeof(struct ASTVariables));
    v->items = NULL;
    v->count = 0;
    return v;
}

struct ASTVariables* ast_vars_push(struct ASTVariables* list,
                                   struct ASTVariable* var,
                                   struct ASTContext* ctx) {
    if (!list) list = ast_vars_empty(ctx);
    size_t old = list->count;
    struct ASTVariable** arr = mgr_alloc(ctx->mem, (old + 1) * sizeof(struct ASTVariable*));
    for (size_t i = 0; i < old; ++i) arr[i] = list->items ? list->items[i] : NULL;
    arr[old] = var;
    list->items = arr;
    list->count = old + 1;
    return list;
}

struct ASTNode* ast_call1(const char* fn_name, struct ASTNode* arg, struct ASTContext* ctx) {
    struct ASTNodes* args = ast_nodes_new(1, ctx);
    args->items[0] = arg;
    return ast_make_call(ast_var(fn_name, ctx), args, ctx);
}

struct ASTNode* ast_call2(const char* fn_name, struct ASTNode* arg1, struct ASTNode* arg2, struct ASTContext* ctx) {
    struct ASTNodes* args = ast_nodes_new(2, ctx);
    args->items[0] = arg1;
    args->items[1] = arg2;
    return ast_make_call(ast_var(fn_name, ctx), args, ctx);
}

struct ASTNode* ast_class(struct ASTContext* ctx,
                          const char* name,
                          struct ASTVariables* fields,
                          struct ASTNodes* methods) {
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
    def->fields = mgr_alloc(ctx->mem, sizeof(struct ASTVariables));

    def->fields->items = NULL;
    def->fields->count = 0;
    def->methods = mgr_alloc(ctx->mem, sizeof(struct ASTNodes));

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
