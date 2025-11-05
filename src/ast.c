#include "ast.h"
#include "allocator/multi_arena_allocator.h"

#include <stdlib.h>
#include <string.h>

static inline struct ASTNode* ast_new(enum ASTExpressionType type, struct ASTContext* ctx) {
    // Allocates all
    struct ASTNode* node = mgr_alloc(ctx->mem, sizeof(struct ASTNode));

    node->type = type;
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
    node->expr.var.label = strdup(name);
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

struct ASTNode* ast_make_assignment(struct ASTVariable** vars, size_t var_count,
                                    struct ASTNode* expr, struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_ASSIGNMENT, ctx);
    node->expr.assign.vars = vars;
    node->expr.assign.var_count = var_count;
    node->expr.assign.expr = expr;
    return node;
}

struct ASTNode* ast_make_if(struct ASTNode* cond,
                            Body yes,
                            Body no,
                            struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_IF, ctx);
    node->expr.if_stmt.condition = cond;
    node->expr.if_stmt.yes_branch = yes;
    node->expr.if_stmt.no_branch = no;
    return node;
}

struct ASTNode* ast_make_call(struct ASTVariable* fn,
                              struct ASTNode** args,
                              size_t count,
                              struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_CALL, ctx);
    node->expr.call.function = fn;
    node->expr.call.args = args;
    node->expr.call.arg_count = count;
    return node;
}

struct ASTNode* ast_make_function(struct ASTVariable* name,
                                  struct ASTVariable** params,
                                  size_t param_count,
                                  Body body,
                                  struct ASTContext* ctx) {
    struct ASTNode* node = ast_new(AST_EXPR_FUNCTION_DEF, ctx);
    node->expr.func_def.name = name;
    node->expr.func_def.params = params;
    node->expr.func_def.param_count = param_count;
    node->expr.func_def.body = body;
    return node;
}

struct ASTNode* ast_make_class(struct ASTVariable* name, struct ASTContext* ctx)
{
    struct ASTNode* node = ast_new(AST_EXPR_CLASS_DEF, ctx);

    struct ASTClassDef* def = &node->expr.class_def;
    def->name = name;

    vec_init(&def->fields, sizeof(struct ASTVariable*));
    vec_init(&def->methods, sizeof(struct ASTFunctionDef*));

    return node;
}

void ast_free_ctx(struct ASTContext* ctx) {
    free_manager(ctx->mem);
};

void ast_free(struct ASTNode* node) {
    if (!node) return;

    switch (node->type) {
        case AST_EXPR_OPERATOR:
            ast_free(node->expr.op_expr.left);
            ast_free(node->expr.op_expr.right);
            break;
        case AST_EXPR_IF:
            ast_free(node->expr.if_stmt.condition);
            // free body vectors
            body_free(&node->expr.if_stmt.yes_branch);
            body_free(&node->expr.if_stmt.no_branch);
            break;
        case AST_EXPR_ASSIGNMENT:
            ast_free(node->expr.assign.expr);
            break;
        case AST_EXPR_FUNCTION_DEF:
            body_free(&node->expr.func_def.body);
            break;
        default:
            break;
    }

    free(node);
}

void body_init(Body* b) {
    vec_init(b, sizeof(struct ASTNode*));
}

void body_push(Body* b, struct ASTNode* n) {
    vec_push(b, &n);
}

void body_free(Body* b) {
    vec_free(b);
}
