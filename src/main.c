// Driver that builds an AST, runs the binder, and generates bytecode

#include <stdio.h>
#include <stdlib.h>

#include "ast.h"
#include "binding.h"
#include "codegen/bytecode.h"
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
    struct ASTVariables* add_decl_params = ast_variables_new(2, &ctx);
    add_decl_params->items[0] = ast_var("x", &ctx);
    add_decl_params->items[1] = ast_var("y", &ctx);
    struct ASTNode* fn_add_decl = ast_make_function(
        ast_var("add", &ctx),
        add_decl_params,
        NULL,
        &ctx
    );
    mark_flag(fn_add_decl, AST_FLAG_FORWARD_DECL);

    // 3) Define class Point with two fields: x, y and one method move(dx,dy)
    struct ASTVariables* fields = ast_variables_new(2, &ctx);
    fields->items[0] = ast_var("x", &ctx);
    fields->items[1] = ast_var("y", &ctx);

    // method move(dx,dy):
    //   x = x + dx;
    //   y = y + dy;
    struct ASTVariables* move_params = ast_variables_new(2, &ctx);
    move_params->items[0] = ast_var("dx", &ctx);
    move_params->items[1] = ast_var("dy", &ctx);

    struct ASTNode* add_x_dx = ast_make_operator(
        AST_ADD,
        ast_make_variable("x", &ctx),
        ast_make_variable("dx", &ctx),
        &ctx
    );
    struct ASTNode* assign_x = ast_make_assignment(fields->items[0], add_x_dx, &ctx);

    struct ASTNode* add_y_dy = ast_make_operator(
        AST_ADD,
        ast_make_variable("y", &ctx),
        ast_make_variable("dy", &ctx),
        &ctx
    );
    struct ASTNode* assign_y = ast_make_assignment(fields->items[1], add_y_dy, &ctx);

    struct ASTNodes* move_body = ast_nodes_new(2, &ctx);
    move_body->items[0] = assign_x;
    move_body->items[1] = assign_y;

    struct ASTNode* method_move = ast_make_function(
        ast_var("move", &ctx),
        move_params,
        move_body,
        &ctx
    );

    struct ASTNodes* methods = ast_nodes_new(1, &ctx);
    methods->items[0] = method_move;

    struct ASTNode* point_def = ast_make_class(
        ast_var("Point", &ctx),
        fields,
        methods,
        &ctx
    );

    // 4) Define add(x, y) { z = x + y; }
    struct ASTVariables* add_params = ast_variables_new(2, &ctx);
    add_params->items[0] = ast_var("x", &ctx);
    add_params->items[1] = ast_var("y", &ctx);

    struct ASTNode* xnode = ast_make_variable("x", &ctx);
    struct ASTNode* ynode = ast_make_variable("y", &ctx);
    struct ASTNode* sum = ast_make_operator(AST_ADD, xnode, ynode, &ctx);

    struct ASTVariable* z = ast_var("z", &ctx);
    struct ASTNode* assign_z = ast_make_assignment(z, sum, &ctx);

    struct ASTNodes* body_add = ast_nodes_new(1, &ctx);
    body_add->items[0] = assign_z;

    struct ASTNode* fn_add = ast_make_function(
        ast_var("add", &ctx),
        add_params,
        body_add,
        &ctx
    );

    // 5) Define additional helpers
    // triple(n) { t = n + n; t = t + n; }
    struct ASTVariables* triple_params = ast_variables_new(1, &ctx);
    triple_params->items[0] = ast_var("n", &ctx);
    struct ASTNode* t1 = ast_make_operator(AST_ADD, ast_make_variable("n", &ctx), ast_make_variable("n", &ctx), &ctx);
    struct ASTVariable* t = ast_var("t", &ctx);
    struct ASTNode* asn_t = ast_make_assignment(t, t1, &ctx);
    struct ASTNode* t2 = ast_make_operator(AST_ADD, ast_make_variable("t", &ctx), ast_make_variable("n", &ctx), &ctx);
    struct ASTNode* asn_t2 = ast_make_assignment(t, t2, &ctx);
    struct ASTNodes* triple_body = ast_nodes_new(2, &ctx);
    triple_body->items[0] = asn_t;
    triple_body->items[1] = asn_t2;
    struct ASTNode* fn_triple = ast_make_function(
        ast_var("triple", &ctx),
        triple_params,
        triple_body,
        &ctx
    );

    // branch_demo(a) { if (1) { u=a+1; v=u+2; } else { u=a+3; } }
    struct ASTVariables* bd_params = ast_variables_new(1, &ctx);
    bd_params->items[0] = ast_var("a", &ctx);
    struct ASTNode* yes_u = ast_make_assignment(ast_var("u", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("a", &ctx), ast_make_variable("1", &ctx), &ctx), &ctx);
    // We don't have integer literals other than double; simulate 1 via literal and a temp var name usage is not ideal.
    // Use literals directly in add: a + 1
    yes_u = ast_make_assignment(ast_var("u", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("a", &ctx), ast_make_int_literal(1, &ctx), &ctx), &ctx);
    struct ASTNode* yes_v = ast_make_assignment(ast_var("v", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("u", &ctx), ast_make_int_literal(2, &ctx), &ctx), &ctx);
    struct ASTNode* no_u = ast_make_assignment(ast_var("u", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("a", &ctx), ast_make_int_literal(3, &ctx), &ctx), &ctx);

    // Build a multi-statement if
    struct ASTNode* cond_true = ast_make_bool_literal(1, &ctx);
    struct ASTNodes* yes_nodes = ast_nodes_new(2, &ctx);
    yes_nodes->items[0] = yes_u;
    yes_nodes->items[1] = yes_v;
    struct ASTNodes* no_nodes = ast_nodes_new(1, &ctx);
    no_nodes->items[0] = no_u;
    struct ASTNode* ifnode = ast_make_if(cond_true, yes_nodes, no_nodes, &ctx);
    struct ASTNodes* bd_body = ast_nodes_new(1, &ctx);
    bd_body->items[0] = ifnode;
    struct ASTNode* fn_branch_demo = ast_make_function(
        ast_var("branch_demo", &ctx),
        bd_params,
        bd_body,
        &ctx
    );

    // 6) Define main() { a=5; b=10; add(a,b); triple(7); branch_demo(42); }
    struct ASTVariable* a = ast_var("a", &ctx);
    struct ASTVariable* b = ast_var("b", &ctx);

    struct ASTNode* asn_a = ast_make_assignment(a, ast_make_float_literal(5.0, &ctx), &ctx);
    struct ASTNode* asn_b = ast_make_assignment(b, ast_make_float_literal(10.0, &ctx), &ctx);

    struct ASTNodes* call_args = ast_nodes_new(2, &ctx);
    call_args->items[0] = ast_make_variable("a", &ctx);
    call_args->items[1] = ast_make_variable("b", &ctx);
    struct ASTNode* call_add = ast_make_call(ast_var("add", &ctx), call_args, &ctx);

    struct ASTNodes* body_main = ast_nodes_new(5, &ctx);
    body_main->items[0] = asn_a;
    body_main->items[1] = asn_b;
    body_main->items[2] = call_add;
    body_main->items[3] = ast_call1("triple", ast_make_int_literal(7, &ctx), &ctx);
    body_main->items[4] = ast_call1("branch_demo", ast_make_int_literal(42, &ctx), &ctx);

    struct ASTNode* fn_main = ast_make_function(
        ast_var("main", &ctx),
        NULL,
        body_main,
        &ctx
    );

    // 7) while_demo(n) { while (n > 0) { n = n - 1; } }
    struct ASTVariables* w_params = ast_variables_new(1, &ctx);
    w_params->items[0] = ast_var("n", &ctx);
    struct ASTNode* cond_n_gt_0 = ast_make_operator(
        AST_GT,
        ast_make_variable("n", &ctx),
        ast_make_int_literal(0, &ctx),
        &ctx
    );
    struct ASTNode* decr_n = ast_make_assignment(
        ast_var("n", &ctx),
        ast_make_operator(AST_SUB, ast_make_variable("n", &ctx), ast_make_int_literal(1, &ctx), &ctx),
        &ctx
    );
    struct ASTNodes* while_body = ast_nodes_new(1, &ctx);
    while_body->items[0] = decr_n;
    struct ASTNode* while_stmt = ast_make_while(cond_n_gt_0, while_body, &ctx);
    struct ASTNodes* while_func_body = ast_nodes_new(1, &ctx);
    while_func_body->items[0] = while_stmt;
    struct ASTNode* fn_while_demo = ast_make_function(
        ast_var("while_demo", &ctx),
        w_params,
        while_func_body,
        &ctx
    );

    // 8) for_loop(i, limit) { for (i = i; limit > i; i = i + 1) { /* empty */ } }
    struct ASTVariables* fl_params = ast_variables_new(2, &ctx);
    fl_params->items[0] = ast_var("i", &ctx);
    fl_params->items[1] = ast_var("limit", &ctx);
    struct ASTNode* cond_limit_gt_i = ast_make_operator(
        AST_GT,
        ast_make_variable("limit", &ctx),
        ast_make_variable("i", &ctx),
        &ctx
    );
    struct ASTNode* incr_i = ast_make_assignment(
        ast_var("i", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("i", &ctx), ast_make_int_literal(1, &ctx), &ctx),
        &ctx
    );
    struct ASTNodes* for_body = ast_nodes_new(0, &ctx);
    struct ASTNode* for_stmt2 = ast_make_for(ast_make_assignment(ast_var("i", &ctx), ast_make_variable("i", &ctx), &ctx),
                     cond_limit_gt_i,
                     incr_i,
                     for_body,
                     &ctx);
    struct ASTNodes* for_func_body = ast_nodes_new(1, &ctx);
    for_func_body->items[0] = for_stmt2;
    struct ASTNode* fn_for_loop = ast_make_function(
        ast_var("for_loop", &ctx),
        fl_params,
        for_func_body,
        &ctx
    );

    // 9) for_demo(limit) { i = 0; for (i = 0; i < limit; i = i + 1) { /* empty */ } }
    struct ASTVariables* fd_params = ast_variables_new(1, &ctx);
    fd_params->items[0] = ast_var("limit", &ctx);
    struct ASTVariable* var_i = ast_var("i", &ctx);
    struct ASTNode* init_i = ast_make_assignment(var_i, ast_make_int_literal(0, &ctx), &ctx);
    struct ASTNodes* for_demo_body = ast_nodes_new(1, &ctx);
    struct ASTNode* cond_i_lt_limit = ast_make_operator(
        AST_GT, // using GT reversed: limit > i is same as i < limit
        ast_make_variable("limit", &ctx),
        ast_make_variable("i", &ctx),
        &ctx
    );
    struct ASTNode* incr_i_2 = ast_make_assignment(
        ast_var("i", &ctx),
        ast_make_operator(AST_ADD, ast_make_variable("i", &ctx), ast_make_int_literal(1, &ctx), &ctx),
        &ctx
    );
    struct ASTNodes* empty_body = ast_nodes_new(0, &ctx);
    struct ASTNode* for_stmt = ast_make_for(init_i, cond_i_lt_limit, incr_i_2, empty_body, &ctx);
    for_demo_body->items[0] = for_stmt;
    struct ASTNode* fn_for_demo = ast_make_function(
        ast_var("for_demo", &ctx),
        fd_params,
        for_demo_body,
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
    vec_push(&program, &fn_while_demo);
    vec_push(&program, &fn_for_loop);
    vec_push(&program, &fn_for_demo);

    // 8) Bind program
    struct BoundProgram bound = bind(&program, &ctx);

    INFO("Program binding complete.");
    INFO("Function count: %zu", bound.functions.count);

    // Print function table
    for (size_t i = 0; i < bound.functions.count; i++) {
        struct FunctionRef* f = vec_get(&bound.functions, i);
        const char* status = f->definition ? "defined" : "forward only";
        printf("Function[%zu]: %s (%s, arity=%zu)\n", i, f->name, status, f->arrity);
    }

    printf("\n");

    // 9) Generate bytecode
    INFO("Starting bytecode generation...");
    struct Vector bytecode = codegen(&program, bound);

    printf("\n=== Generated Bytecode (%zu instructions) ===\n", bytecode.count);

    // Helper function to print instruction names
    const char* opcode_names[] = {
        "LOAD_STACK", "LOAD_HEAP", "LOAD_DATA", "LOAD_IMM",
        "STORE_STACK", "STORE_HEAP", "STORE_DATA",
        "ADD", "SUB", "MUL", "DIV",
        "CMP_LT", "CMP_GT", "CMP_EQ", "CMP_NEQ",
        "JZ", "JNZ", "JMP",
        "CALL", "RET",
        "PUSH", "POP",
        "HALT"
    };

    for (size_t i = 0; i < bytecode.count; i++) {
        struct CG_Instruction* instr = vec_get(&bytecode, i);
        printf("[%04zu] %-12s", i, opcode_names[instr->opcode]);

        // Print operands based on instruction type
        switch (instr->opcode) {
            case 0: case 1: case 2: case 3: // LOADs
            case 4: case 5: case 6:         // STOREs
            case 7: case 8: case 9: case 10: // Arithmetic
            case 11: case 12: case 13: case 14: // Comparisons
                printf(" r%d", instr->operand1);
                if (instr->operand2 != 0 || instr->operand3 != 0) {
                    printf(", %d", instr->operand2);
                    if (instr->operand3 != 0) {
                        printf(", %d", instr->operand3);
                    }
                }
                break;
            case 15: case 16: case 17: // Jumps
                printf(" %d", instr->operand1);
                if (instr->operand2 != 0) {
                    printf(", %d", instr->operand2);
                }
                break;
            case 18: // CALL
                printf(" func_%d", instr->operand1);
                break;
            case 19: // RET
                break;
            case 20: case 21: // PUSH/POP
                printf(" r%d", instr->operand1);
                break;
            case 22: // HALT
                break;
        }
        printf("\n");
    }

    printf("\n=== Bytecode generation complete ===\n");

    // 10) Cleanup
    vec_free(&program);
    vec_free(&bound.functions);
    vec_free(&bound.symbols);
    vec_free(&bytecode);
    ast_free_ctx(&ctx);
    return 0;
}
