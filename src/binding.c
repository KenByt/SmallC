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

struct Symbol* lookup_sym_ctx(struct BindContext* ctx, const char* label) {
    for (struct BindContext* it = ctx; it != NULL; it = it->parent) {
        if (!it->symbols) continue;
        struct Symbol* found = lookup_sym(it->symbols, label);
        if (found) return found;
    }
    return NULL;
}

static const char* node_name(const struct ASTNode* node) {
    if (!node) return NULL;
    switch (node->type) {
        case AST_EXPR_FUNCTION_DEF:
            return node->expr.func_def.name ? node->expr.func_def.name->label : NULL;
        case AST_EXPR_CLASS_DEF:
            return node->expr.class_def.name ? node->expr.class_def.name->label : NULL;
        default:
            return NULL;
    }
}

static struct ForwardDecl* lookup_forward(struct Vector* list, enum ASTExpressionType type, const char* name) {
    if (!list || !name) {WARN("Looked up forward definition for empty list or name");};

    for (size_t i = 0; i < list->count; i++) {
        struct ForwardDecl* entry = vec_get(list, i);
        if (entry->type == type && strcmp(entry->name, name) == 0) return entry;
    }
    return NULL;
}

static void register_forward_decl(struct BindContext* ctx, struct ASTNode* node) {
    if (!ctx || !ctx->forward_decls) return;

    const char* name = node_name(node);
    if (!name) return;

    if (lookup_forward(ctx->forward_decls, node->type, name)) return;

    struct ForwardDecl decl = {
        .type = node->type,
        .name = name,
        .node = node
    };
    vec_push(ctx->forward_decls, &decl);
}

static void resolve_forward_decl(struct BindContext* ctx, struct ASTNode* node) {
    if (!ctx || !ctx->forward_decls) return;

    const char* name = node_name(node);
    if (!name) return;

    for (size_t i = 0; i < ctx->forward_decls->count; i++) {
        struct ForwardDecl* entry = vec_get(ctx->forward_decls, i);
        if (entry->type == node->type && strcmp(entry->name, name) == 0) {
            struct ForwardDecl* last = vec_get(ctx->forward_decls, ctx->forward_decls->count - 1);
            if (entry != last) *entry = *last;
            ctx->forward_decls->count -= 1;
            return;
        }
    }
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
    if (!ctx->frame) {
        FATAL_ERR("assign_stack used without a function frame");
    }
    addr->addr.stack.offset = ctx->frame->stack_cursor++;
    if (ctx->frame->stack_cursor > ctx->frame->frame_size) {
        ctx->frame->frame_size = ctx->frame->stack_cursor;
    }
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

static struct BindContext new_subcontext(struct BindContext* parent, enum BindingMode new_mode) {
    struct BindContext sub = *parent; // inherit all ptrs & cursors from parent
    sub.mode = new_mode;

    struct Vector* new_syms = mgr_alloc(parent->mem, sizeof(struct Vector));
    // Each new context gets its own symbol table unless you want to share
    vec_init(new_syms, sizeof(struct Symbol));

    sub.symbols = new_syms;
    sub.parent = parent;       // chain for lookup to outer scope
    sub.frame = parent->frame; // share function frame for nested blocks
    sub.forward_decls = parent->forward_decls;

    return sub;
}

static struct BindContext new_function_context(struct BindContext* parent) {
    struct BindContext fn = *parent; // inherit global/shared tables
    fn.mode = BIND_MODE_FUNCTION_BODY;

    struct Vector* new_syms = mgr_alloc(parent->mem, sizeof(struct Vector));
    vec_init(new_syms, sizeof(struct Symbol));
    fn.symbols = new_syms;
    fn.parent = parent;

    struct BindFrame* frame = mgr_alloc(parent->mem, sizeof(struct BindFrame));
    frame->stack_cursor = 0;
    frame->frame_size = 0;
    fn.frame = frame;

    fn.forward_decls = parent->forward_decls;
    return fn;
}

void bind_node(struct ASTNode* node, struct BindContext* ctx) {
    // Binds the pieces of the node that need memory.
    // when we enter a new scope, create a local copy of context, mutate, and pass the copy’s address downward

    if (!node) { WARN("Empty node passed during binding."); return; };

    VERBOSE_INFO("bind_node: type=%d", node->type);

    const int is_forward_decl = (node->flags & AST_FLAG_FORWARD_DECL) != 0;

    if (is_forward_decl && node->type != AST_EXPR_FUNCTION_DEF) {
        register_forward_decl(ctx, node);
        VERBOSE_INFO("Registered forward declaration for node type %d", node->type);
        return;
    }

    if (!is_forward_decl && node->type != AST_EXPR_FUNCTION_DEF) {
        resolve_forward_decl(ctx, node);
    }

    switch (node->type) {
        case AST_EXPR_ASSIGNMENT: {
            struct ASTAssignment* asn = &node->expr.assign;

            for (size_t i = 0; i < asn->vars->count; i++) {
                struct ASTVariable* var = asn->vars->items[i];
                struct Symbol* sym = lookup_sym_ctx(ctx, var->label);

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
                struct BindContext expr_ctx = new_subcontext(ctx, BIND_MODE_CONDITION);

                bind_node(asn->expr, &expr_ctx);
            } else {
                bind_node(asn->expr, ctx);
            }

            // Do not infer or propagate types here.

            break;
        }

        case AST_EXPR_IF: {
            struct ASTIf* ifs = &node->expr.if_stmt;

            bind_node(ifs->condition, ctx);

            if (ifs->yes_branch) {
                for (size_t i = 0; i < ifs->yes_branch->count; i++) {
                    struct ASTNode* n = ifs->yes_branch->items[i];
                    bind_node(n, ctx);
                }
            }

            if (ifs->no_branch) {
                for (size_t i = 0; i < ifs->no_branch->count; i++) {
                    struct ASTNode* n = ifs->no_branch->items[i];
                    bind_node(n, ctx);
                }
            }
            
            break;
        }
        case AST_EXPR_WHILE: {
            struct ASTWhileLoop* wl = &node->expr.while_loop;
            // Evaluate condition in the same context
            if (wl->condition) bind_node(wl->condition, ctx);
            // Body gets a subcontext (new symbol table, shared frame)
            struct BindContext body_ctx = new_subcontext(ctx, BIND_MODE_FUNCTION_BODY);
            if (wl->body) {
                for (size_t i = 0; i < wl->body->count; i++) {
                    struct ASTNode* n = wl->body->items[i];
                    bind_node(n, &body_ctx);
                }
            }
            break;
        }
        case AST_EXPR_FOR: {
            struct ASTForLoop* fl = &node->expr.for_loop;
            // Loop-local scope
            struct BindContext loop_ctx = new_subcontext(ctx, BIND_MODE_FUNCTION_BODY);
            if (fl->init) bind_node(fl->init, &loop_ctx);
            if (fl->condition) bind_node(fl->condition, &loop_ctx);
            if (fl->body) {
                for (size_t i = 0; i < fl->body->count; i++) {
                    struct ASTNode* n = fl->body->items[i];
                    bind_node(n, &loop_ctx);
                }
            }
            if (fl->increment) bind_node(fl->increment, &loop_ctx);
            break;
        }
        
        case AST_EXPR_OPERATOR: {
            struct ASTBinaryOp* op = &node->expr.op_expr;
            bind_node(op->left, ctx);
            bind_node(op->right, ctx);
            // Do not infer operator result types.
            break;
        }
        
        case AST_EXPR_FUNCTION_DEF: {
            struct ASTFunctionDef* fn = &node->expr.func_def;
            const char* fname = fn->name ? fn->name->label : "<unnamed>";

            struct FunctionRef* existing = lookup_function(ctx->functions, fn->name->label);
            VERBOSE_INFO("bind_node: entering function def for '%s' (params=%zu, body=%zu) @ %p",
                         fname,
                         fn->params ? fn->params->count : 0,
                         fn->body ? fn->body->count : 0,
                         (void*)existing);

            const int is_forward_decl = (node->flags & AST_FLAG_FORWARD_DECL) != 0;
            if (is_forward_decl) {
                register_forward_decl(ctx, node);
                if (existing) {
                    if (existing->definition) {
                        WARN("Forward declaration after definition ignored for %s", fname);
                    } else {
                        existing->arrity = fn->params ? fn->params->count : 0;
                        VERBOSE_INFO("Updated forward declaration for '%s'", fname);
                    }
                } else {
                    struct FunctionRef decl = {
                        .name = fn->name->label,
                        .index = ctx->functions->count,
                        .entry_offset = 0,
                        .arrity = fn->params ? fn->params->count : 0,
                        .definition = NULL,
                        .local_symbols = NULL
                    };
                    vec_push(ctx->functions, &decl);
                    VERBOSE_INFO("Registered forward declaration for '%s', count now %zu",
                                 fname,
                                 ctx->functions->count);
                }
                break;
            }

            resolve_forward_decl(ctx, node);

            if (existing) { // Already exists
                if (existing->definition) {
                    FATAL_ERR("Function already defined: %s", fn->name->label);
                } else {
                    existing->arrity = fn->params ? fn->params->count : 0;
                    existing->entry_offset = 0; // or placeholder until codegen
                    existing->definition = node;
                    VERBOSE_INFO("Function '%s' was forward-declared", fn->name->label);
                }
            } else { // Create new FunctionRef
                struct FunctionRef new_fn = {
                    .name = fn->name->label,
                    .index = ctx->functions->count,
                    .entry_offset = 0,
                    .arrity = fn->params ? fn->params->count : 0,
                    .definition = node,
                    .local_symbols = NULL  // Will be set below
                };
                vec_push(ctx->functions, &new_fn);
                VERBOSE_INFO("bind_node: pushed new function '%s', count now %zu",
                             new_fn.name,
                             ctx->functions->count);
                existing = vec_get(ctx->functions, ctx->functions->count - 1);
            }

            // Create local scope for parameters and body
            struct BindContext body_ctx = new_function_context(ctx);
            VERBOSE_INFO("bind_node: body_ctx.symbols=%p", (void*)body_ctx.symbols);

            // assign addresses for each parameter
            for (size_t i = 0; i < (fn->params ? fn->params->count : 0); i++) {
                VERBOSE_INFO("bind_node: binding param[%zu]", i);

                struct ASTVariable* param = fn->params->items[i];
                struct Symbol new_sym = { .var = param };

                assign_address(&new_sym.addr, &body_ctx);
                vec_push(body_ctx.symbols, &new_sym);

                struct Symbol* stored = vec_get(body_ctx.symbols, body_ctx.symbols->count - 1);
                param->addr = &stored->addr;
            }

            // bind statements in function body
            if (fn->body) {
                for (size_t i = 0; i < fn->body->count; i++) {
                    struct ASTNode* stmt = fn->body->items[i];
                    bind_node(stmt, &body_ctx);
                }
            }

            // Save the local symbol table in the FunctionRef
            existing->local_symbols = body_ctx.symbols;

            INFO("Bound function '%s' (params=%zu, body=%zu, locals=%zu)",
                 fname,
                 fn->params ? fn->params->count : 0,
                 fn->body ? fn->body->count : 0,
                 body_ctx.symbols->count);
            VERBOSE_INFO("Function frame size for '%s' = %zu", fname, body_ctx.frame->frame_size);
            break;
        }
            
            case AST_EXPR_CLASS_DEF: {
              struct ASTClassDef* cls = &node->expr.class_def;
              VERBOSE_INFO("Binding class %s", cls->name->label);
              
              struct Vector class_symbols; // temporary for binding-only symbol table
              vec_init(&class_symbols, sizeof(struct Symbol));
              
              for (size_t i = 0; i < (cls->fields ? cls->fields->count : 0); i++) {
                struct ASTVariable* field = cls->fields->items[i];
                struct Symbol new_sym = { .var = field };

                assign_address(&new_sym.addr, ctx);  // put decl of fields in DATA segment
                vec_push(&class_symbols, &new_sym);

                field->addr = &((struct Symbol*)class_symbols.data)[class_symbols.count - 1].addr;
              }
              // Subcontext: shares memory manager and functions table, but uses class symbols
              struct BindContext class_ctx = new_subcontext(ctx, BIND_MODE_FUNCTION_BODY);
              class_ctx.symbols = &class_symbols;
              
              // Each method is just another function node — but inside class_ctx
              for (size_t i = 0; i < (cls->methods ? cls->methods->count : 0); i++) {
                struct ASTNode* method_node = cls->methods->items[i];
                bind_node(method_node, &class_ctx);
              }
              
              INFO("Bound class '%s' with %zu fields and %zu methods", cls->name->label,
                   cls->fields ? cls->fields->count : 0,
                   cls->methods ? cls->methods->count : 0);
              break;
            }
        case AST_EXPR_CALL: {
            struct ASTCall* call = &node->expr.call;

            // Bind arguments
            if (call->args) {
                for (size_t i = 0; i < call->args->count; i++) {
                    bind_node(call->args->items[i], ctx);
                }
            }

            // Try to resolve function immediately
            call->target = lookup_function(ctx->functions, call->function->label);

            if (!call->target) {
                VERBOSE_INFO("Function '%s' not yet resolved, will retry in second pass",
                            call->function->label);
            } else {
                VERBOSE_INFO("Resolved call to '%s' (arity=%zu)",
                            call->function->label, call->target->arrity);
            }

            break;
        }

        case AST_EXPR_VARIABLE:
            node->flags |= AST_FLAG_LVALUE;
            // Do not infer variable node type from symbols.
            break;

        default:
            break;
    }
}

struct BoundProgram bind(ASTChain* nodes, struct ASTContext* ast_ctx) { // ASTProgram := Vector<FunctionRef>
    struct BoundProgram result;
    struct Vector pending_calls;  // Vector<ASTCall*>
    struct Vector forward_decls;  // Vector<ForwardDecl>

    result.mem = *ast_ctx->mem;

    vec_init(&result.functions, sizeof(struct FunctionRef)); // Vector<FunctionRef>
    vec_init(&result.symbols, sizeof(struct Symbol)); // Symbols bindings table: Vector<Symbol*>

    vec_init(&pending_calls, sizeof(struct ASTCall*));
    vec_init(&forward_decls, sizeof(struct ForwardDecl));

    struct BindContext bind_context = {
        .mem = &result.mem,
        .mode = BIND_MODE_GLOBAL,
        .functions = &result.functions,
        .symbols = &result.symbols,
        .forward_decls = &forward_decls,
        .parent = NULL,
        .heap_cursor = 0,
        .data_cursor = 0,
        .frame = NULL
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
        else if (!fn->definition) {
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

    if (forward_decls.count != 0) {
        for (size_t i = 0; i < forward_decls.count; i++) {
            struct ForwardDecl* missing = vec_get(&forward_decls, i);
            const char* name = missing->name ? missing->name : "<unnamed>";
            FATAL_ERR("Unresolved forward declaration: %s (type=%d)", name, missing->type);
        }
    }
    
    vec_free(&forward_decls);

    INFO("AST allocated %zu bytes, used %zu for %zu program nodes",
        manager_total_allocated_bytes(&result.mem),
        manager_total_used_bytes(&result.mem),
        nodes->count);

    return result;
}
