#include <stdlib.h>
#include <string.h>

#include "binding.h"
#include "ast.h"

#include "memory/vector.h"

/*
Traverse tree. If node is an assignment, bind address. If it is a call, resolve label.
Address: index in the data section (see struct DataAddr in binding.h)
*/

struct Symbol* lookup_sym(struct Vector* symtab, const char* label) {
    for (size_t i = 0; i < symtab->count; i++) {
        struct Symbol* el = vec_get(symtab, i);  // assuming Vector stores Symbol (not Symbol*)
        if (strcmp(el->var->label, label) == 0) return el;
    }
    return NULL;
}

struct FunctionRef* lookup_function(struct Vector* functions, const char* label) {
    for (size_t i = 0; i < functions->count; i++) {
        struct FunctionRef* f = vec_get(functions, i);
        if (strcmp(f->name, label) == 0)
            return f;
    }
    return NULL;
}

void assign_stack(struct MemAddress* addr, struct BindContext* ctx) {
    addr->storage = STACK;
    addr->addr.stack.offset = ctx->stack_cursor++;
}

void assign_heap(struct MemAddress* addr, struct BindContext* ctx) {
    addr->storage = HEAP;
    addr->addr.heap.offset = ctx->heap_cursor++;
}

void assign_data(struct MemAddress* addr, struct BindContext* ctx) {
    addr->storage = DATA;
    addr->addr.data.index = ctx->data_cursor++;
}

void assign_address(struct MemAddress* addr, struct BindContext* ctx) {
    switch (ctx->mode) {
        case BIND_MODE_GLOBAL:
            assign_data(addr, ctx);
            break;

        case BIND_MODE_CLASS_FIELD:
        case BIND_MODE_FUNCTION_PARAM:
            assign_heap(addr, ctx);
            break;

        case BIND_MODE_FUNCTION_BODY:
        default:
            assign_stack(addr, ctx);
            break;
    }
}

static struct BindContext make_subcontext(struct BindContext* parent, enum BindingMode new_mode) {
    struct BindContext sub = *parent; // copy everything (function table, etc.)
    sub.mode = new_mode;

    // Each new context gets its own symbol table unless you want to share
    struct Vector* new_syms = mgr_alloc(parent->mem, sizeof(struct Vector));
    vec_init(new_syms, sizeof(struct Symbol));
    sub.symbols = new_syms;

    return sub;
}

void bind_node(struct ASTNode* node, struct BindContext* ctx) {
    // Binds the pieces of the node that need memory.
    // when we enter a new scope, create a local copy of context, mutate, and pass the copy’s address downward

    if (!node) { WARN("Empty node passed during binding."); return; };

    VERBOSE_INFO("bind_node: type=%d", node->type);

    switch (node->type) {
        case AST_EXPR_ASSIGNMENT: {
            struct ASTAssignment* asn = &node->expr.assign;

            for (size_t i = 0; i < asn->var_count; i++) {
                struct ASTVariable* var = asn->vars[i];
                struct Symbol* sym = lookup_sym(ctx->symbols, var->label);

                if (!sym) {
                    struct Symbol new_sym = { .var = var };
                    assign_address(&new_sym.addr, ctx);
                    vec_push(ctx->symbols, &new_sym);
                    struct Symbol* stored = vec_get(ctx->symbols, ctx->symbols->count - 1);
                    var->addr = &stored->addr;
                } else {
                    var->addr = &sym->addr;
                }
            }

            // does this assignment returns a value? give one back (i.e if ((a=b) < 3) expr... vs a=b)
            if (ctx->mode == BIND_MODE_CONDITION) {
                mark_flag(node, AST_FLAG_RETURNS_VALUE);
                struct BindContext expr_ctx = make_subcontext(ctx, BIND_MODE_CONDITION);

                bind_node(asn->expr, &expr_ctx);
            } else {
                bind_node(asn->expr, ctx);
            }

            break;
        }

        case AST_EXPR_IF: {
            struct ASTIf* ifs = &node->expr.if_stmt;

            bind_node(ifs->condition, ctx);
            
            for (size_t i = 0; i < ifs->yes_branch.count; i++) {
                struct ASTNode* n = *(struct ASTNode**)vec_get(&ifs->yes_branch, i);
                bind_node(n, ctx);
            }
            
            for (size_t i = 0; i < ifs->no_branch.count; i++) {
                struct ASTNode* n = *(struct ASTNode**)vec_get(&ifs->no_branch, i);
                bind_node(n, ctx);
            }
            
            break;
        }
        
        case AST_EXPR_OPERATOR: {
            struct ASTBinaryOp* op = &node->expr.op_expr;
            bind_node(op->left, ctx);
            bind_node(op->right, ctx);
            break;
        }
        
        case AST_EXPR_FUNCTION_DEF: {
            struct ASTFunctionDef* fn = &node->expr.func_def;
            const char* fname = fn->name ? fn->name->label : "<unnamed>";

            struct FunctionRef* existing = lookup_function(ctx->functions, fn->name->label);
            VERBOSE_INFO("bind_node: entering function def for '%s' (params=%zu, body=%zu) @ %p",
                         fname,
                         fn->param_count,
                         fn->body.count,
                         (void*)existing);

            const int is_forward_decl = (node->flags & AST_FLAG_FORWARD_DECL) != 0;
            if (is_forward_decl) {
                if (existing) {
                    if (existing->state == FUNCTION_DEFINED) {
                        WARN("Forward declaration after definition ignored for %s", fname);
                    } else {
                        existing->arrity = fn->param_count;
                        VERBOSE_INFO("Updated forward declaration for '%s'", fname);
                    }
                } else {
                    struct FunctionRef decl = {
                        .name = fn->name->label,
                        .state = FUNCTION_DECLARED,
                        .index = ctx->functions->count,
                        .entry_offset = 0,
                        .arrity = fn->param_count
                    };
                    vec_push(ctx->functions, &decl);
                    VERBOSE_INFO("Registered forward declaration for '%s', count now %zu",
                                 fname,
                                 ctx->functions->count);
                }
                break;
            }

            if (existing) { // Already exists
                if (existing->state == FUNCTION_DEFINED) {
                    FATAL_ERR("Function already defined: %s", fn->name->label);
                } else {
                    existing->state = FUNCTION_DEFINED;
                    existing->arrity = fn->param_count;
                    existing->entry_offset = 0; // or placeholder until codegen
                    VERBOSE_INFO("Function '%s' was forward-declared", fn->name->label);
                }
            } else { // Create new FunctionRef
                struct FunctionRef new_fn = {
                    .name = fn->name->label,
                    .state = FUNCTION_DEFINED,
                    .index = ctx->functions->count,
                    .entry_offset = 0,
                    .arrity = fn->param_count
                };
                vec_push(ctx->functions, &new_fn);
                VERBOSE_INFO("bind_node: pushed new function '%s', count now %zu",
                             new_fn.name,
                             ctx->functions->count);
                existing = vec_get(ctx->functions, ctx->functions->count - 1);
            }

            // Create local scope for parameters and body
            struct BindContext body_ctx = make_subcontext(ctx, BIND_MODE_FUNCTION_BODY);
            VERBOSE_INFO("bind_node: body_ctx.symbols=%p", (void*)body_ctx.symbols);

            // assign addresses for each parameter
            for (size_t i = 0; i < fn->param_count; i++) {
                VERBOSE_INFO("bind_node: binding param[%zu]", i);

                struct ASTVariable* param = fn->params[i];
                struct Symbol new_sym = { .var = param };

                assign_address(&new_sym.addr, &body_ctx);
                vec_push(body_ctx.symbols, &new_sym);

                struct Symbol* stored = vec_get(body_ctx.symbols, body_ctx.symbols->count - 1);
                param->addr = &stored->addr;
            }

            // bind statements in function body
            for (size_t i = 0; i < fn->body.count; i++) {
                struct ASTNode* stmt = *(struct ASTNode**)vec_get(&fn->body, i);
                bind_node(stmt, &body_ctx);
            }
            INFO("Bound function '%s' (params=%zu, body=%zu, locals=%zu)",
                 fname,
                 fn->param_count,
                 fn->body.count,
                 body_ctx.symbols->count);
            break;
        }
            
            case AST_EXPR_CLASS_DEF: {
              struct ASTClassDef* cls = &node->expr.class_def;
              VERBOSE_INFO("Binding class %s", cls->name->label);
              
              struct Vector class_symbols; // Create a vector of symbols for the class’s fields
              vec_init(&class_symbols, sizeof(struct Symbol));
              
              for (size_t i = 0; i < cls->fields.count; i++) {
                struct ASTVariable* field = *(struct ASTVariable**)vec_get(&cls->fields, i);
                struct Symbol new_sym = { .var = field };

                assign_address(&new_sym.addr, ctx);  // put decl of fields in DATA segment
                vec_push(&class_symbols, &new_sym);

                field->addr = &((struct Symbol*)class_symbols.data)[class_symbols.count - 1].addr;
              }
              // Subcontext: shares memory manager and functions table, but uses class symbols
              struct BindContext class_ctx = make_subcontext(ctx, BIND_MODE_FUNCTION_BODY);
              class_ctx.symbols = &class_symbols;
              
              // Each method is just another function node — but inside class_ctx
              for (size_t i = 0; i < cls->methods.count; i++) {
                struct ASTNode* method_node = *(struct ASTNode**)vec_get(&cls->methods, i);
                bind_node(method_node, &class_ctx);
              }
              
              INFO("Bound class '%s' with %zu fields and %zu methods", cls->name->label, cls->fields.count, cls->methods.count);
              break;
            }
        case AST_EXPR_VARIABLE:
            node->flags |= AST_FLAG_LVALUE;
            break;

        default:
            break;
    }
}

struct BoundProgram bind(ASTProgram* nodes) { // ASTProgram := Vector<FunctionRef>
    struct BoundProgram result;
    struct Vector pending_calls;  // Vector<ASTCall*>

    init_manager(&result.mem); // Manager
    vec_init(&result.functions, sizeof(struct FunctionRef)); // Vector<FunctionRef>
    vec_init(&result.symbols, sizeof(struct Symbol)); // Symbols bindings table: Vector<Symbol*>

    vec_init(&pending_calls, sizeof(struct ASTCall*));

    struct BindContext bind_context = {
        .mem = &result.mem,
        .mode = BIND_MODE_GLOBAL,
        .functions = &result.functions,
        .symbols = &result.symbols
    };
    
    VERBOSE_INFO("bind(): nodes->count = %zu", nodes->count);

    for (size_t i = 0; i < nodes->count; i++) {
        struct ASTNode** slot = vec_get(nodes, i);     // slot is ASTNode**
        struct ASTNode*  n    = slot ? *slot : NULL;   // n is ASTNode*
        VERBOSE_INFO("bind(): node[%zu] value=%p", i, (void*)n);
        bind_node(n, &bind_context);
    }
    
    for (size_t i = 0; i < pending_calls.count; i++) { // Pass 2: Resolve pending calls here
        struct ASTCall* call = *(struct ASTCall**)vec_get(&pending_calls, i);
        struct FunctionRef* fn = lookup_function(&result.functions, call->function->label);
        
        if (!fn) {
            FATAL_ERR("Unresolved function: %s", call->function->label);
        } 
        else if (fn->state != FUNCTION_DEFINED) {
            FATAL_ERR("Function declared but never defined: %s", call->function->label);
        } 
        else {
            call->target = fn;
            INFO("Resolved call to defined function: %s", fn->name);
        }
    }
    
    INFO("Bound %zu functions & %zu symbols (%zu pending calls resolved)",
        result.functions.count, result.symbols.count, pending_calls.count);
    
    vec_free(&pending_calls);

    return result;
}
