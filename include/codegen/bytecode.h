#pragma once

#include "binding.h"
#include "ast.h"
#include "memory/vector.h"

// Bytecode instruction set
enum CG_Instructions {
    // Load/Store operations
    LOAD_STACK,     // Load from stack offset into register: LOAD_STACK reg, offset
    LOAD_HEAP,      // Load from heap address into register: LOAD_HEAP reg, offset
    LOAD_DATA,      // Load from data section into register: LOAD_DATA reg, index
    LOAD_IMM,       // Load immediate value into register: LOAD_IMM reg, value

    STORE_STACK,    // Store register to stack offset: STORE_STACK reg, offset
    STORE_HEAP,     // Store register to heap address: STORE_HEAP reg, offset
    STORE_DATA,     // Store register to data section: STORE_DATA reg, index

    // Arithmetic operations
    ADD,            // ADD dest_reg, src_reg1, src_reg2
    SUB,            // SUB dest_reg, src_reg1, src_reg2
    MUL,            // MUL dest_reg, src_reg1, src_reg2
    DIV,            // DIV dest_reg, src_reg1, src_reg2

    // Comparison operations
    CMP_LT,         // Compare less than: CMP_LT dest_reg, src_reg1, src_reg2
    CMP_GT,         // Compare greater than
    CMP_EQ,         // Compare equal
    CMP_NEQ,        // Compare not equal

    // Control flow
    JZ,             // Jump if zero: JZ reg, offset
    JNZ,            // Jump if not zero
    JMP,            // Unconditional jump: JMP offset

    // Function operations
    CALL,           // Call function: CALL function_index
    RET,            // Return from function

    // Stack frame management
    PUSH,           // Push register onto stack
    POP,            // Pop from stack into register

    HALT            // Halt execution
};

struct CG_Instruction {
    enum CG_Instructions opcode;
    int operand1;   // Can be register, offset, or immediate value
    int operand2;   // Second operand (for 3-operand instructions)
    int operand3;   // Third operand
};

// Generate bytecode from bound AST
struct Vector codegen(ASTChain* nodes, struct BoundProgram bound_program);
