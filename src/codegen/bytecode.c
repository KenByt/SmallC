#include "codegen/bytecode.h"
#include "config.h"

// Code generation context for tracking register allocation and temps
struct CodegenContext {
    int next_register;      // Next available register
    int next_temp_stack;    // Next temporary stack slot for expression results
    struct Vector* code;    // Output bytecode vector
    struct BoundProgram* bound_program;  // Access to symbol table for lookups
    struct Vector* local_symbols;  // Function-local symbol table (params + locals)
};

// Helper: Emit a bytecode instruction
static void emit(struct CodegenContext* ctx, enum CG_Instructions opcode, int op1, int op2, int op3) {
    struct CG_Instruction instr = {
        .opcode = opcode,
        .operand1 = op1,
        .operand2 = op2,
        .operand3 = op3
    };
    vec_push(ctx->code, &instr);
}

// Helper: Allocate a register for intermediate results
static int alloc_register(struct CodegenContext* ctx) {
    return ctx->next_register++;
}

// Helper: Free a register (simple version - just decrement)
static void free_register(struct CodegenContext* ctx) {
    if (ctx->next_register > 0) {
        ctx->next_register--;
    }
}

// Load a variable's value into a register based on its storage class
static int codegen_load_variable(struct ASTVariable* var, struct CodegenContext* ctx) {
    // If the variable doesn't have an address, try to look it up in the symbol table
    struct MemAddress* addr = var->addr;
    if (!addr) {
        VERBOSE_INFO("Variable '%s' has no address, searching symbol table", var->label);

        // First check local symbols (function params and locals)
        struct Symbol* sym = NULL;
        if (ctx->local_symbols) {
            sym = lookup_sym(ctx->local_symbols, var->label);
            if (sym) {
                VERBOSE_INFO("Found '%s' in local symbol table", var->label);
            }
        }

        // Fall back to global symbols
        if (!sym) {
            sym = lookup_sym(&ctx->bound_program->symbols, var->label);
            if (sym) {
                VERBOSE_INFO("Found '%s' in global symbol table", var->label);
            }
        }

        if (sym) {
            addr = &sym->addr;
        } else {
            FATAL_ERR("Variable '%s' not found in any symbol table", var->label);
        }
    }

    int reg = alloc_register(ctx);

    switch (addr->storage) {
        case STACK:
            emit(ctx, LOAD_STACK, reg, addr->addr.stack.offset, 0);
            VERBOSE_INFO("LOAD_STACK r%d, stack[%d]  # %s", reg, addr->addr.stack.offset, var->label);
            break;

        case HEAP:
            emit(ctx, LOAD_HEAP, reg, addr->addr.heap.offset, 0);
            VERBOSE_INFO("LOAD_HEAP r%d, heap[%d]  # %s", reg, addr->addr.heap.offset, var->label);
            break;

        case DATA:
            emit(ctx, LOAD_DATA, reg, addr->addr.data.index, 0);
            VERBOSE_INFO("LOAD_DATA r%d, data[%d]  # %s", reg, addr->addr.data.index, var->label);
            break;
    }

    return reg;
}

// Store a register's value to a variable based on its storage class
static void codegen_store_variable(struct ASTVariable* var, int src_reg, struct CodegenContext* ctx) {
    if (!var->addr) {
        FATAL_ERR("Variable '%s' has no address assigned during binding", var->label);
    }

    switch (var->addr->storage) {
        case STACK:
            emit(ctx, STORE_STACK, src_reg, var->addr->addr.stack.offset, 0);
            VERBOSE_INFO("STORE_STACK r%d, stack[%d]  # %s", src_reg, var->addr->addr.stack.offset, var->label);
            break;

        case HEAP:
            emit(ctx, STORE_HEAP, src_reg, var->addr->addr.heap.offset, 0);
            VERBOSE_INFO("STORE_HEAP r%d, heap[%d]  # %s", src_reg, var->addr->addr.heap.offset, var->label);
            break;

        case DATA:
            emit(ctx, STORE_DATA, src_reg, var->addr->addr.data.index, 0);
            VERBOSE_INFO("STORE_DATA r%d, data[%d]  # %s", src_reg, var->addr->addr.data.index, var->label);
            break;
    }
}

// Forward declaration for recursive expression codegen
static int codegen_expression(struct ASTNode* node, struct CodegenContext* ctx);

// Generate code for a binary operation
static int codegen_binary_op(struct ASTBinaryOp* op, struct CodegenContext* ctx) {
    // Evaluate left operand
    int left_reg = codegen_expression(op->left, ctx);

    // Evaluate right operand
    int right_reg = codegen_expression(op->right, ctx);

    // Allocate destination register
    int dest_reg = alloc_register(ctx);

    // Emit appropriate instruction based on operator
    switch (op->op) {
        case AST_ADD:
            emit(ctx, ADD, dest_reg, left_reg, right_reg);
            VERBOSE_INFO("ADD r%d, r%d, r%d", dest_reg, left_reg, right_reg);
            break;

        case AST_SUB:
            emit(ctx, SUB, dest_reg, left_reg, right_reg);
            VERBOSE_INFO("SUB r%d, r%d, r%d", dest_reg, left_reg, right_reg);
            break;

        case AST_MULT:
            emit(ctx, MUL, dest_reg, left_reg, right_reg);
            VERBOSE_INFO("MUL r%d, r%d, r%d", dest_reg, left_reg, right_reg);
            break;

        case AST_SHIFT_L:
            emit(ctx, MUL, dest_reg, left_reg, right_reg);  // Placeholder
            VERBOSE_INFO("SHIFT_L r%d, r%d, r%d", dest_reg, left_reg, right_reg);
            break;

        case AST_SHIFT_R:
            emit(ctx, DIV, dest_reg, left_reg, right_reg);  // Placeholder
            VERBOSE_INFO("SHIFT_R r%d, r%d, r%d", dest_reg, left_reg, right_reg);
            break;

        case AST_GT:
            emit(ctx, CMP_GT, dest_reg, left_reg, right_reg);
            VERBOSE_INFO("CMP_GT r%d, r%d, r%d", dest_reg, left_reg, right_reg);
            break;

        default:
            WARN("Unsupported operator: %d", op->op);
            break;
    }

    // Free the operand registers
    free_register(ctx);  // right_reg
    free_register(ctx);  // left_reg

    return dest_reg;
}

// Generate code for any expression (returns register containing result)
static int codegen_expression(struct ASTNode* node, struct CodegenContext* ctx) {
    if (!node) {
        FATAL_ERR("NULL node in codegen_expression");
    }

    switch (node->type) {
        case AST_EXPR_LITERAL: {
            int reg = alloc_register(ctx);
            emit(ctx, LOAD_IMM, reg, (int)node->expr.literal.value, 0);
            VERBOSE_INFO("LOAD_IMM r%d, %d", reg, (int)node->expr.literal.value);
            return reg;
        }

        case AST_EXPR_VARIABLE: {
            return codegen_load_variable(&node->expr.var, ctx);
        }

        case AST_EXPR_OPERATOR: {
            return codegen_binary_op(&node->expr.op_expr, ctx);
        }

        case AST_EXPR_ASSIGNMENT: {
            // Assignment can be used as an expression (e.g., if ((a = b) < 3))
            struct ASTAssignment* asn = &node->expr.assign;

            // Evaluate the right-hand side expression
            int value_reg = codegen_expression(asn->expr, ctx);

            // Store to all target variables
            for (size_t i = 0; i < asn->vars->count; i++) {
                struct ASTVariable* var = asn->vars->items[i];
                codegen_store_variable(var, value_reg, ctx);
            }

            // Assignment expression returns the assigned value
            return value_reg;
        }

        default:
            WARN("Unsupported expression type in codegen: %d", node->type);
            return alloc_register(ctx);  // Return dummy register
    }
}

void codegen_node(struct ASTNode* node, struct BoundProgram* bound_program, struct CodegenContext* ctx) {
    if (!node) {
        WARN("NULL node in codegen_node");
        return;
    }

    switch (node->type) {
        case AST_EXPR_ASSIGNMENT: {
            struct ASTAssignment* asn = &node->expr.assign;

            INFO("Generating code for assignment to %zu variable(s)", asn->vars->count);

            // Evaluate the right-hand side expression into a register
            int value_reg = codegen_expression(asn->expr, ctx);

            // Store the result to each target variable
            // This handles cases like: a = b = c = expr
            for (size_t i = 0; i < asn->vars->count; i++) {
                struct ASTVariable* var = asn->vars->items[i];

                // If this is a new local variable (has an address from binding but not in our local table yet)
                if (var->addr && ctx->local_symbols) {
                    struct Symbol* existing = lookup_sym(ctx->local_symbols, var->label);
                    if (!existing) {
                        struct Symbol sym = { .var = var, .addr = *var->addr };
                        vec_push(ctx->local_symbols, &sym);
                        VERBOSE_INFO("Added local var '%s' to symbol table", var->label);
                    }
                }

                codegen_store_variable(var, value_reg, ctx);
            }

            // Free the register holding the value
            free_register(ctx);

            break;
        }

        case AST_EXPR_IF: {
            struct ASTIf* ifs = &node->expr.if_stmt;

            // Evaluate condition
            int cond_reg = codegen_expression(ifs->condition, ctx);

            // Jump to else branch if condition is zero
            int else_jump_pos = ctx->code->count;
            emit(ctx, JZ, cond_reg, 0, 0);  // Patch this later
            free_register(ctx);

            // Generate yes branch
            if (ifs->yes_branch) {
                for (size_t i = 0; i < ifs->yes_branch->count; i++) {
                    codegen_node(ifs->yes_branch->items[i], bound_program, ctx);
                }
            }

            // Jump over else branch
            int end_jump_pos = ctx->code->count;
            emit(ctx, JMP, 0, 0, 0);  // Patch this later

            // Patch else jump to point here
            struct CG_Instruction* else_instr = vec_get(ctx->code, else_jump_pos);
            else_instr->operand2 = ctx->code->count - else_jump_pos;

            // Generate no branch
            if (ifs->no_branch) {
                for (size_t i = 0; i < ifs->no_branch->count; i++) {
                    codegen_node(ifs->no_branch->items[i], bound_program, ctx);
                }
            }

            // Patch end jump to point here
            struct CG_Instruction* end_instr = vec_get(ctx->code, end_jump_pos);
            end_instr->operand1 = ctx->code->count - end_jump_pos;

            break;
        }

        case AST_EXPR_WHILE: {
            struct ASTWhileLoop* wl = &node->expr.while_loop;

            // Mark loop start
            int loop_start = ctx->code->count;

            // Evaluate condition
            int cond_reg = codegen_expression(wl->condition, ctx);

            // Jump to end if condition is zero
            int end_jump_pos = ctx->code->count;
            emit(ctx, JZ, cond_reg, 0, 0);  // Patch this later
            free_register(ctx);

            // Generate loop body
            if (wl->body) {
                for (size_t i = 0; i < wl->body->count; i++) {
                    codegen_node(wl->body->items[i], bound_program, ctx);
                }
            }

            // Jump back to loop start
            emit(ctx, JMP, loop_start - ctx->code->count, 0, 0);

            // Patch end jump to point here
            struct CG_Instruction* end_instr = vec_get(ctx->code, end_jump_pos);
            end_instr->operand2 = ctx->code->count - end_jump_pos;

            break;
        }

        case AST_EXPR_FOR: {
            struct ASTForLoop* fl = &node->expr.for_loop;

            // Generate initialization
            if (fl->init) {
                codegen_node(fl->init, bound_program, ctx);
            }

            // Mark loop start (where condition is evaluated)
            int loop_start = ctx->code->count;

            // Evaluate condition (if NULL, treated as always true)
            int end_jump_pos = -1;
            if (fl->condition) {
                int cond_reg = codegen_expression(fl->condition, ctx);
                end_jump_pos = ctx->code->count;
                emit(ctx, JZ, cond_reg, 0, 0);  // Patch this later
                free_register(ctx);
            }

            // Generate loop body
            if (fl->body) {
                for (size_t i = 0; i < fl->body->count; i++) {
                    codegen_node(fl->body->items[i], bound_program, ctx);
                }
            }

            // Generate increment
            if (fl->increment) {
                (void)codegen_expression(fl->increment, ctx);
                free_register(ctx);  // Result is discarded
            }

            // Jump back to loop start
            emit(ctx, JMP, loop_start - ctx->code->count, 0, 0);

            // Patch end jump to point here (if condition exists)
            if (end_jump_pos >= 0) {
                struct CG_Instruction* end_instr = vec_get(ctx->code, end_jump_pos);
                end_instr->operand2 = ctx->code->count - end_jump_pos;
            }

            break;
        }

        case AST_EXPR_CALL: {
            struct ASTCall* call = &node->expr.call;

            // Look up the function if not already resolved
            if (!call->target) {
                call->target = lookup_function(&ctx->bound_program->functions, call->function->label);
                if (!call->target) {
                    FATAL_ERR("Function '%s' not found", call->function->label);
                }
            }

            INFO("Generating code for function call to '%s' with %zu arguments",
                 call->function->label,
                 call->args ? call->args->count : 0);

            // Evaluate and push arguments (in order)
            if (call->args) {
                for (size_t i = 0; i < call->args->count; i++) {
                    struct ASTNode* arg = call->args->items[i];
                    int arg_reg = codegen_expression(arg, ctx);
                    emit(ctx, PUSH, arg_reg, 0, 0);
                    free_register(ctx);
                    VERBOSE_INFO("PUSH r%d  # arg %zu", arg_reg, i);
                }
            }

            // Emit call instruction
            emit(ctx, CALL, call->target->index, 0, 0);
            VERBOSE_INFO("CALL %zu  # %s", call->target->index, call->function->label);

            break;
        }

        case AST_EXPR_FUNCTION_DEF: {
            struct ASTFunctionDef* fn = &node->expr.func_def;
            const char* fname = fn->name ? fn->name->label : "<unnamed>";

            INFO("Generating code for function '%s' with %zu params",
                 fname,
                 fn->params ? fn->params->count : 0);

            // Mark function entry point (this should be stored in FunctionRef during a separate pass)
            VERBOSE_INFO("Function '%s' starts at bytecode offset %zu", fname, ctx->code->count);

            // Create a local symbol table from function parameters
            struct Vector local_syms;
            vec_init(&local_syms, sizeof(struct Symbol));

            if (fn->params) {
                for (size_t i = 0; i < fn->params->count; i++) {
                    struct ASTVariable* param = fn->params->items[i];
                    if (param->addr) {
                        struct Symbol sym = { .var = param, .addr = *param->addr };
                        vec_push(&local_syms, &sym);
                        VERBOSE_INFO("Added param '%s' to local symbols", param->label);
                    }
                }
            }

            // Save previous local symbols and set new ones
            struct Vector* prev_locals = ctx->local_symbols;
            ctx->local_symbols = &local_syms;

            // Generate function body
            if (fn->body) {
                for (size_t i = 0; i < fn->body->count; i++) {
                    codegen_node(fn->body->items[i], bound_program, ctx);
                }
            }

            // Restore previous local symbols
            ctx->local_symbols = prev_locals;
            vec_free(&local_syms);

            // Emit implicit return at end of function
            emit(ctx, RET, 0, 0, 0);
            VERBOSE_INFO("RET  # implicit return from %s", fname);

            break;
        }

        case AST_EXPR_CLASS_DEF: {
            // Classes don't generate code directly - just process methods
            struct ASTClassDef* cls = &node->expr.class_def;
            VERBOSE_INFO("Skipping class definition '%s' (methods handled separately)",
                         cls->name ? cls->name->label : "<unnamed>");
            break;
        }

        default:
            VERBOSE_INFO("Skipping codegen for node type %d", node->type);
            break;
    }
}

struct Vector codegen(ASTChain* nodes, struct BoundProgram bound_program) { // Vector<CG_Instruction>
    struct Vector code;
    vec_init(&code, sizeof(struct CG_Instruction));

    struct CodegenContext ctx = {
        .next_register = 0,
        .next_temp_stack = 0,
        .code = &code,
        .bound_program = &bound_program,
        .local_symbols = NULL  // Set per-function during codegen
    };

    INFO("Starting bytecode generation for %zu top-level nodes", nodes->count);

    for (size_t i = 0; i < nodes->count; i++) {
        struct ASTNode** node_ptr = vec_get(nodes, i);
        struct ASTNode* node = node_ptr ? *node_ptr : NULL;

        if (node) {
            codegen_node(node, &bound_program, &ctx);
        }
    }

    // Emit HALT instruction at the end
    emit(&ctx, HALT, 0, 0, 0);

    INFO("Bytecode generation complete: %zu instructions emitted", code.count);

    return code;
}
