#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "allocator/multi_arena_allocator.h"
#include "memory/vector.h"
#include "config.h"
#include "binding.h"

int main(void) {
    // --- Step 1. Build AST manually ---
    // fn add(x, y) { z = x + y; }

    struct ASTVariable* x = malloc(sizeof(struct ASTVariable));
    struct ASTVariable* y = malloc(sizeof(struct ASTVariable));
    struct ASTVariable* z = malloc(sizeof(struct ASTVariable));
    x->label = "x"; x->addr = NULL;
    y->label = "y"; y->addr = NULL;
    z->label = "z"; z->addr = NULL;

    // z = x + y
    struct ASTNode* xnode = ast_make_variable(x->label);
    struct ASTNode* ynode = ast_make_variable(y->label);
    struct ASTNode* add_expr = ast_make_operator(AST_ADD, xnode, ynode);

    struct ASTVariable** zvars = malloc(sizeof(struct ASTVariable*));
    zvars[0] = z;
    struct ASTNode* assign_z = ast_make_assignment(zvars, 1, add_expr);

    // function body
    Body body_add;
    body_init(&body_add);
    body_push(&body_add, assign_z);

    // params
    struct ASTVariable** params_add = malloc(2 * sizeof(struct ASTVariable*));
    params_add[0] = x;
    params_add[1] = y;

    struct ASTVariable* fn_add_name = malloc(sizeof(struct ASTVariable));
    fn_add_name->label = "add"; fn_add_name->addr = NULL;

    struct ASTNode* fn_add = ast_make_function(fn_add_name, params_add, 2, body_add);

    // --- Step 2. fn main() { a=5; b=10; add(a,b); } ---

    struct ASTVariable* a = malloc(sizeof(struct ASTVariable));
    struct ASTVariable* b = malloc(sizeof(struct ASTVariable));
    a->label = "a"; a->addr = NULL;
    b->label = "b"; b->addr = NULL;

    struct ASTNode* lit5 = ast_make_literal(5.0);
    struct ASTNode* lit10 = ast_make_literal(10.0);

    struct ASTVariable** a_list = malloc(sizeof(struct ASTVariable*));
    a_list[0] = a;
    struct ASTNode* asn_a = ast_make_assignment(a_list, 1, lit5);

    struct ASTVariable** b_list = malloc(sizeof(struct ASTVariable*));
    b_list[0] = b;
    struct ASTNode* asn_b = ast_make_assignment(b_list, 1, lit10);

    // call add(a, b)
    struct ASTNode* a_ref = ast_make_variable(a->label);
    struct ASTNode* b_ref = ast_make_variable(b->label);
    struct ASTNode** args = malloc(2 * sizeof(struct ASTNode*));
    args[0] = a_ref; args[1] = b_ref;

    struct ASTVariable* fn_add_ref = malloc(sizeof(struct ASTVariable));
    fn_add_ref->label = "add"; fn_add_ref->addr = NULL;

    struct ASTNode* call_add = ast_make_call(fn_add_ref, args, 2);

    Body body_main;
    body_init(&body_main);
    body_push(&body_main, asn_a);
    body_push(&body_main, asn_b);
    body_push(&body_main, call_add);

    struct ASTVariable* fn_main_name = malloc(sizeof(struct ASTVariable));
    fn_main_name->label = "main"; fn_main_name->addr = NULL;

    struct ASTNode* fn_main = ast_make_function(fn_main_name, NULL, 0, body_main);

    // --- Step 3. Create top-level ASTProgram ---
    ASTProgram program;
    vec_init(&program, sizeof(struct ASTNode*));
    vec_push(&program, &fn_add);
    vec_push(&program, &fn_main);

    // --- Step 4. Run binder ---
    struct BoundProgram bound = bind(&program);

    // --- Step 5. Inspect results ---
    INFO("Program binding complete.");
    INFO("Function count: %zu", bound.functions.count);
    INFO("Symbol count: %zu", bound.symbols.count);

    struct Vector* ftable = &bound.functions;
    for (size_t i = 0; i < ftable->count; i++) {
        struct FunctionRef* f = vec_get(ftable, i);
        printf("Function[%zu]: %s (state=%d, arity=%zu)\n",
               i, f->name, f->state, f->arrity);
    }

    // --- Step 6. Cleanup ---
    vec_free(&program);
    vec_free(&bound.functions);
    vec_free(&bound.symbols);
    free_manager(&bound.mem);
    return 0;
}
