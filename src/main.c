#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "allocator/multi_arena_allocator.h"
#include "memory/vector.h"
#include "config.h"
#include "binding.h"

static struct ASTVariable* make_var(const char* name) {
    struct ASTVariable* v = malloc(sizeof(struct ASTVariable));
    if (!v) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    v->label = name;
    v->addr = NULL;
    return v;
}

int main(void) {
    // --- Step 1. Forward declare class Point ---
    struct ASTVariable* point_decl_name = make_var("Point");
    struct ASTNode* point_decl = ast_make_class(point_decl_name);
    point_decl->flags |= AST_FLAG_FORWARD_DECL;

    // --- Step 2. Forward declare fn add(x, y); ---
    Body add_decl_body = (Body){0};
    struct ASTVariable* x_decl = make_var("x");
    struct ASTVariable* y_decl = make_var("y");
    struct ASTVariable** add_decl_params = malloc(2 * sizeof(struct ASTVariable*));
    add_decl_params[0] = x_decl;
    add_decl_params[1] = y_decl;
    struct ASTVariable* fn_add_decl_name = make_var("add");
    struct ASTNode* fn_add_decl = ast_make_function(fn_add_decl_name, add_decl_params, 2, add_decl_body);
    fn_add_decl->flags |= AST_FLAG_FORWARD_DECL;

    // --- Step 3. Define class Point with two fields ---
    struct ASTVariable* point_name = make_var("Point");
    struct ASTNode* point_class = ast_make_class(point_name);

    struct ASTClassDef* point_def = &point_class->expr.class_def;
    struct ASTVariable* field_x = make_var("x");
    struct ASTVariable* field_y = make_var("y");
    vec_push(&point_def->fields, &field_x);
    vec_push(&point_def->fields, &field_y);

    // --- Step 4. Define fn add(x, y) { z = x + y; } ---
    struct ASTVariable* x = make_var("x");
    struct ASTVariable* y = make_var("y");
    struct ASTVariable* z = make_var("z");

    struct ASTNode* xnode = ast_make_variable(x->label);
    struct ASTNode* ynode = ast_make_variable(y->label);
    struct ASTNode* add_expr = ast_make_operator(AST_ADD, xnode, ynode);

    struct ASTVariable** zvars = malloc(sizeof(struct ASTVariable*));
    zvars[0] = z;
    struct ASTNode* assign_z = ast_make_assignment(zvars, 1, add_expr);

    Body body_add;
    body_init(&body_add);
    body_push(&body_add, assign_z);

    struct ASTVariable** params_add = malloc(2 * sizeof(struct ASTVariable*));
    params_add[0] = x;
    params_add[1] = y;

    struct ASTVariable* fn_add_name = make_var("add");
    struct ASTNode* fn_add = ast_make_function(fn_add_name, params_add, 2, body_add);

    // --- Step 5. Define fn main() that instantiates Point and uses add ---
    struct ASTVariable* a = make_var("a");
    struct ASTVariable* b = make_var("b");

    struct ASTNode* lit5 = ast_make_literal(5.0);
    struct ASTNode* lit10 = ast_make_literal(10.0);

    struct ASTVariable** a_list = malloc(sizeof(struct ASTVariable*));
    a_list[0] = a;
    struct ASTNode* asn_a = ast_make_assignment(a_list, 1, lit5);

    struct ASTVariable** b_list = malloc(sizeof(struct ASTVariable*));
    b_list[0] = b;
    struct ASTNode* asn_b = ast_make_assignment(b_list, 1, lit10);

    struct ASTVariable* p = make_var("p");
    struct ASTVariable* point_ctor = make_var(point_name->label);
    struct ASTNode** ctor_args = malloc(2 * sizeof(struct ASTNode*));
    ctor_args[0] = ast_make_variable(a->label);
    ctor_args[1] = ast_make_variable(b->label);
    struct ASTNode* call_point_ctor = ast_make_call(point_ctor, ctor_args, 2);
    struct ASTVariable** p_list = malloc(sizeof(struct ASTVariable*));
    p_list[0] = p;
    struct ASTNode* asn_point = ast_make_assignment(p_list, 1, call_point_ctor);

    struct ASTNode** add_args = malloc(2 * sizeof(struct ASTNode*));
    add_args[0] = ast_make_variable(a->label);
    add_args[1] = ast_make_variable(b->label);
    struct ASTVariable* fn_add_ref = make_var("add");
    struct ASTNode* call_add = ast_make_call(fn_add_ref, add_args, 2);

    Body body_main;
    body_init(&body_main);
    body_push(&body_main, asn_a);
    body_push(&body_main, asn_b);
    body_push(&body_main, asn_point);
    body_push(&body_main, call_add);

    struct ASTVariable* fn_main_name = make_var("main");
    struct ASTNode* fn_main = ast_make_function(fn_main_name, NULL, 0, body_main);

    // --- Step 6. Create top-level ASTProgram ---
    ASTProgram program;
    vec_init(&program, sizeof(struct ASTNode*));
    vec_push(&program, &point_decl);
    vec_push(&program, &fn_add_decl);
    vec_push(&program, &fn_main);
    vec_push(&program, &point_class);
    vec_push(&program, &fn_add);

    // --- Step 7. Run binder ---
    struct BoundProgram bound = bind(&program);

    // --- Step 8. Inspect results ---
    INFO("Program binding complete.");
    INFO("Function count: %zu", bound.functions.count);
    INFO("Symbol count: %zu", bound.symbols.count);

    struct Vector* ftable = &bound.functions;
    for (size_t i = 0; i < ftable->count; i++) {
        struct FunctionRef* f = vec_get(ftable, i);
        const char* status = f->definition ? "defined" : "declared";
        printf("Function[%zu]: %s (%s, arity=%zu)\n",
               i, f->name, status, f->arrity);
    }

    // --- Step 9. Cleanup ---
    vec_free(&program);
    vec_free(&bound.functions);
    vec_free(&bound.symbols);
    free_manager(&bound.mem);
    return 0;
}
