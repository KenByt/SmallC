struct BoundNode {
    enum BoundNodeType type;
    union BoundExpr expr;
};

struct BoundProgram {
    struct Vector nodes;           // Vector<BoundNode*>
    struct FunctionTable functions;
    struct Vector symbols;
};
