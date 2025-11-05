// Driver that builds an AST and runs the binder

#include <stdio.h>
#include <stdlib.h>

#include "ast.h"
#include "binding.h"
#include "memory/vector.h"
#include "allocator/multi_arena_allocator.h"
#include "config.h"

int main(void) {
    // Initialize allocator manager and AST context
    Manager mgr;
    init_manager(&mgr);
    struct ASTContext ctx = { .mem = &mgr };

    // 1) Forward declare class Point
    struct ASTNode* point_fwd = ast_class_new(&ctx, "Point");
    mark_flag(point_fwd, AST_FLAG_FORWARD_DECL);

    // 2) Forward declare function add(x, y)
    struct ASTVariable** add_decl_params = ast_make_variables(2, &ctx);
    add_decl_params[0] = ast_var("x", &ctx);
    add_decl_params[1] = ast_var("y", &ctx);
    struct ASTNode* fn_add_decl = ast_make_function(
        ast_var("add", &ctx),
        add_decl_params, 2,
        NULL, 0,
        &ctx
    );
    mark_flag(fn_add_decl, AST_FLAG_FORWARD_DECL);

    // 3) Define class Point with two fields: x, y
    struct ASTVariable** fields = ast_make_variables(2, &ctx);
    fields[0] = ast_var("x", &ctx);
    fields[1] = ast_var("y", &ctx);
    struct ASTNode* point_def = ast_make_class(
        ast_var("Point", &ctx),
        fields, 2,
        NULL, 0,
        &ctx
    );

    // 4) Define add(x, y) { z = x + y; }
    struct ASTVariable** add_params = ast_make_variables(2, &ctx);
    add_params[0] = ast_var("x", &ctx);
    add_params[1] = ast_var("y", &ctx);

    struct ASTNode* xnode = ast_make_variable("x", &ctx);
    struct ASTNode* ynode = ast_make_variable("y", &ctx);
    struct ASTNode* sum = ast_make_operator(AST_ADD, xnode, ynode, &ctx);

    struct ASTVariable* z = ast_var("z", &ctx);
    struct ASTNode* assign_z = ast_make_assignment(z, sum, &ctx);

    struct ASTNode** body_add = ast_ctx_alloc(&ctx, 1 * sizeof(struct ASTNode*));
    body_add[0] = assign_z;

    struct ASTNode* fn_add = ast_make_function(
        ast_var("add", &ctx),
        add_params, 2,
        body_add, 1,
        &ctx
    );

    // 5) Define main() { a=5; b=10; add(a,b); }
    struct ASTVariable* a = ast_var("a", &ctx);
    struct ASTVariable* b = ast_var("b", &ctx);

    struct ASTNode* asn_a = ast_make_assignment(a, ast_make_literal(5.0, &ctx), &ctx);
    struct ASTNode* asn_b = ast_make_assignment(b, ast_make_literal(10.0, &ctx), &ctx);

    struct ASTNode** call_args = ast_make_call_args(2, &ctx);
    call_args[0] = ast_make_variable("a", &ctx);
    call_args[1] = ast_make_variable("b", &ctx);
    struct ASTNode* call_add = ast_make_call(ast_var("add", &ctx), call_args, 2, &ctx);

    struct ASTNode** body_main = ast_ctx_alloc(&ctx, 3 * sizeof(struct ASTNode*));
    body_main[0] = asn_a;
    body_main[1] = asn_b;
    body_main[2] = call_add;

    struct ASTNode* fn_main = ast_make_function(
        ast_var("main", &ctx),
        NULL, 0,
        body_main, 3,
        &ctx
    );

    // 6) Build top-level program (ASTChain = Vector<ASTNode*>)
    ASTChain program;
    vec_init(&program, sizeof(struct ASTNode*));
    vec_push(&program, &point_fwd);
    vec_push(&program, &fn_add_decl);
    vec_push(&program, &point_def);
    vec_push(&program, &fn_add);
    vec_push(&program, &fn_main);

    // 7) Bind program
    struct BoundProgram bound = bind(&program, &ctx);

    // 9) Cleanup
    vec_free(&program);
    vec_free(&bound.functions);
    vec_free(&bound.symbols);
    ast_free_ctx(&ctx);
    return 0;
}
