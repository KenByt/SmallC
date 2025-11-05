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

    // 3) Define class Point with two fields: x, y and one method move(dx,dy)
    struct ASTVariable** fields = ast_make_variables(2, &ctx);
    fields[0] = ast_var("x", &ctx);
    fields[1] = ast_var("y", &ctx);

    // method move(dx,dy):
    //   x = x + dx;
    //   y = y + dy;
    struct ASTVariable** move_params = ast_make_variables(2, &ctx);
    move_params[0] = ast_var("dx", &ctx);
    move_params[1] = ast_var("dy", &ctx);

    struct ASTNode* add_x_dx = ast_make_operator(
        AST_ADD,
        ast_make_variable("x", &ctx),
        ast_make_variable("dx", &ctx),
        &ctx
    );
    struct ASTNode* assign_x = ast_make_assignment(fields[0], add_x_dx, &ctx);

    struct ASTNode* add_y_dy = ast_make_operator(
        AST_ADD,
        ast_make_variable("y", &ctx),
        ast_make_variable("dy", &ctx),
        &ctx
    );
    struct ASTNode* assign_y = ast_make_assignment(fields[1], add_y_dy, &ctx);

    struct ASTNode** move_body = ast_ctx_alloc(&ctx, 2 * sizeof(struct ASTNode*));
    move_body[0] = assign_x;
    move_body[1] = assign_y;

    struct ASTNode* method_move = ast_make_function(
        ast_var("move", &ctx),
        move_params, 2,
        move_body, 2,
        &ctx
    );

    struct ASTNode** methods = ast_ctx_alloc(&ctx, 1 * sizeof(struct ASTNode*));
    methods[0] = method_move;

    struct ASTNode* point_def = ast_make_class(
        ast_var("Point", &ctx),
        fields, 2,
        methods, 1,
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

    // 5) Define additional helpers
    // triple(n) { t = n + n; t = t + n; }
    struct ASTVariable** triple_params = ast_make_variables(1, &ctx);
    triple_params[0] = ast_var("n", &ctx);
    struct ASTNode* t1 = ast_make_operator(AST_ADD, ast_make_variable("n", &ctx), ast_make_variable("n", &ctx), &ctx);
    struct ASTVariable* t = ast_var("t", &ctx);
    struct ASTNode* asn_t = ast_make_assignment(t, t1, &ctx);
    struct ASTNode* t2 = ast_make_operator(AST_ADD, ast_make_variable("t", &ctx), ast_make_variable("n", &ctx), &ctx);
    struct ASTNode* asn_t2 = ast_make_assignment(t, t2, &ctx);
    struct ASTNode** triple_body = ast_ctx_alloc(&ctx, 2 * sizeof(struct ASTNode*));
    triple_body[0] = asn_t;
    triple_body[1] = asn_t2;
    struct ASTNode* fn_triple = ast_make_function(
        ast_var("triple", &ctx),
        triple_params, 1,
        triple_body, 2,
        &ctx
    );

    // branch_demo(a) { if (1) { u=a+1; v=u+2; } else { u=a+3; } }
    struct ASTVariable** bd_params = ast_make_variables(1, &ctx);
    bd_params[0] = ast_var("a", &ctx);
    struct ASTNode* yes_u = ast_make_assignment(ast_var("u", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("a", &ctx), ast_make_variable("1", &ctx), &ctx), &ctx);
    // We don't have integer literals other than double; simulate 1 via literal and a temp var name usage is not ideal.
    // Use literals directly in add: a + 1
    yes_u = ast_make_assignment(ast_var("u", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("a", &ctx), ast_make_literal(1, &ctx), &ctx), &ctx);
    struct ASTNode* yes_v = ast_make_assignment(ast_var("v", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("u", &ctx), ast_make_literal(2, &ctx), &ctx), &ctx);
    struct ASTNode* no_u = ast_make_assignment(ast_var("u", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("a", &ctx), ast_make_literal(3, &ctx), &ctx), &ctx);

    // Build a multi-statement if
    struct ASTNode* cond_true = ast_make_literal(1, &ctx);
    struct ASTNode* ifnode = ast_make_if(cond_true, NULL, NULL, &ctx);
    vec_push(&ifnode->expr.if_stmt.yes_branch, &yes_u);
    vec_push(&ifnode->expr.if_stmt.yes_branch, &yes_v);
    vec_push(&ifnode->expr.if_stmt.no_branch, &no_u);
    struct ASTNode** bd_body = ast_ctx_alloc(&ctx, 1 * sizeof(struct ASTNode*));
    bd_body[0] = ifnode;
    struct ASTNode* fn_branch_demo = ast_make_function(
        ast_var("branch_demo", &ctx),
        bd_params, 1,
        bd_body, 1,
        &ctx
    );

    // 6) Define main() { a=5; b=10; add(a,b); triple(7); branch_demo(42); }
    struct ASTVariable* a = ast_var("a", &ctx);
    struct ASTVariable* b = ast_var("b", &ctx);

    struct ASTNode* asn_a = ast_make_assignment(a, ast_make_literal(5.0, &ctx), &ctx);
    struct ASTNode* asn_b = ast_make_assignment(b, ast_make_literal(10.0, &ctx), &ctx);

    struct ASTNode** call_args = ast_make_call_args(2, &ctx);
    call_args[0] = ast_make_variable("a", &ctx);
    call_args[1] = ast_make_variable("b", &ctx);
    struct ASTNode* call_add = ast_make_call(ast_var("add", &ctx), call_args, 2, &ctx);

    struct ASTNode** body_main = ast_ctx_alloc(&ctx, 5 * sizeof(struct ASTNode*));
    body_main[0] = asn_a;
    body_main[1] = asn_b;
    body_main[2] = call_add;
    body_main[3] = ast_call1("triple", ast_make_literal(7, &ctx), &ctx);
    body_main[4] = ast_call1("branch_demo", ast_make_literal(42, &ctx), &ctx);

    struct ASTNode* fn_main = ast_make_function(
        ast_var("main", &ctx),
        NULL, 0,
        body_main, 5,
        &ctx
    );

    // 7) Build top-level program (ASTChain = Vector<ASTNode*>)
    ASTChain program;
    vec_init(&program, sizeof(struct ASTNode*));
    vec_push(&program, &point_fwd);
    vec_push(&program, &fn_add_decl);
    vec_push(&program, &point_def);
    vec_push(&program, &fn_add);
    vec_push(&program, &fn_triple);
    vec_push(&program, &fn_branch_demo);
    vec_push(&program, &fn_main);

    // 8) Bind program
    struct BoundProgram bound = bind(&program, &ctx);

    // 10) Cleanup
    vec_free(&program);
    vec_free(&bound.functions);
    vec_free(&bound.symbols);
    ast_free_ctx(&ctx);
    return 0;
}
