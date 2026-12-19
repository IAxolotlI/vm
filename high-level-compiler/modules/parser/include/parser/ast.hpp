#pragma once
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>

namespace parser::ast {

struct Location {
    size_t line;
    size_t col;
};

enum class Op {
    // Binary
    ADD,
    SUB,
    MUL,
    DIV,
    EQUAL,
    NOT_EQUAL,
    AND,
    OR,
    // Unary
    NEG,
    NOT,
    // Comparison
    MORE,
    LESS,
    MORE_OR_EQUAL,
    LESS_OR_EQUAL
};

enum class Types {
    UNRESOLVED,
    INT,
    FLOAT,
    BOOL,
    STRING,
    VOID
};

struct Type {
    Type(Types base_=Types::UNRESOLVED, bool is_array_=false): base(base_), is_array(is_array_) {}
    Types base;
    bool is_array;
    bool operator==(const Type&) const = default;
};

struct Node {
    Location loc;
    explicit Node(Location loc_): loc(loc_) {}
    virtual ~Node() = default;
};
struct Expr : Node {
    explicit Expr(Location loc_): Node(loc_) {}
    Type type = Types::UNRESOLVED;
};
struct Stmt : Node {
    explicit Stmt(Location loc_): Node(loc_) {}
};
struct Decl : Node {
    explicit Decl(Location loc_): Node(loc_) {}
};

// =====================================
// Expr
// =====================================
struct IntLit : Expr {
    IntLit(Location loc_, int64_t val_): Expr(loc_), val(val_)  {}
    int64_t val;
};

struct FloatLit : Expr {
    FloatLit(Location loc_, double val_): Expr(loc_), val(val_)  {}
    double val;
};

struct BoolLit : Expr {
    BoolLit(Location loc_, bool val_): Expr(loc_), val(val_)  {}
    bool val;
};

struct StringLit : Expr {
    StringLit(Location loc_, std::string val_): Expr(loc_), val(std::move(val_)) {}
    std::string val;
};

struct ArrayAllocExpr : Expr {
    ArrayAllocExpr(Location loc_, Types element_type_, size_t size_)
        : Expr(loc_), element_type(element_type_), size(size_) {}
    Types element_type;
    size_t size;
};

struct ArrayIndexExpr : Expr {
    ArrayIndexExpr(Location loc_, Expr* array_, Expr* index_): Expr(loc_), array(array_), index(index_) {}
    Expr* array;
    Expr* index;
};

struct BinExpr : Expr {
    BinExpr(Location loc_): Expr(loc_) {}
    BinExpr(Location loc_, Op op_, Expr* lhs_, Expr* rhs_): Expr(loc_), op(op_), lhs(lhs_), rhs(rhs_)  {}
    Op op; 
    Expr* lhs=nullptr;
    Expr* rhs=nullptr;
};

struct UnaryExpr : Expr {
    UnaryExpr(Location loc_, Op op_, Expr* lhs_): Expr(loc_), op(op_), lhs(lhs_)  {}
    Op op; 
    Expr* lhs=nullptr;
};

struct VarRef : Expr {
    VarRef(Location loc_, std::string name_): Expr(loc_), name(name_)  {}
    std::string name;
};

struct ExprFuncCall : Expr {
    ExprFuncCall(Location loc_, std::string name_, std::vector<Expr*> args_): Expr(loc_), name(name_), args(args_) {}
    std::string name;
    std::vector<Expr*> args;
};

enum class AssignOp {
    ASSIGN,
    ADD_ASSIGN,
    SUB_ASSIGN,
    MUL_ASSIGN,
    DIV_ASSIGN
};

struct AssignExpr: Expr {
    AssignExpr(Location loc_, AssignOp op_, Expr* lhs_, Expr* value_): Expr(loc_), op(op_), lhs(lhs_), value(value_) {}
    AssignOp op;
    Expr* lhs=nullptr;
    Expr* value = nullptr;
};

// =====================================
// Stmt
// =====================================

struct BreakStmt : Stmt {
    explicit BreakStmt(Location loc_): Stmt(loc_) {}
};

struct ContinueStmt : Stmt {
    explicit ContinueStmt(Location loc_): Stmt(loc_) {}
};

struct ReturnStmt : Stmt {
    ReturnStmt(Location loc_): Stmt(loc_) {}
    // no type field, because expression already holds type
    Expr* val = nullptr; // nullptr - for "return;"
};

struct LocalVarDecl: Stmt {
    LocalVarDecl(Location loc_): Stmt(loc_) {}
    std::string name;
    Type type;
    Expr* val = nullptr;
};

struct Block : Stmt {
    explicit Block(Location loc_): Stmt(loc_) {}
    std::vector<Stmt*> content;
};

struct IfStmt : Stmt {
    IfStmt(Location loc_): Stmt(loc_) {}
    Expr* condition=nullptr;
    Stmt* then_branch=nullptr;
    Stmt* else_branch=nullptr; // nullptr - no else branch
};

struct WhileStmt : Stmt {
    WhileStmt(Location loc_): Stmt(loc_) {}
    Expr* condition=nullptr;
    Stmt* content=nullptr;
};

struct ExprStmt : Stmt {
    ExprStmt(Location loc_): Stmt(loc_) {}
    Expr* expr=nullptr;
};

// =====================================
// Decl
// =====================================
struct FuncArgs {
    Location loc;
    std::string name;
    Type type;
};

struct GlobalVarDecl : Decl {
    GlobalVarDecl(Location loc_): Decl(loc_) {}; 
    GlobalVarDecl(Location loc_, std::string name_, Type type_, Expr* val_): Decl(loc_), name(name_), type(type_), val(val_) {}
    std::string name;
    Type type;
    Expr* val=nullptr;
    bool is_extern=false;
};

struct FuncDecl : Decl {
    FuncDecl(Location loc_): Decl(loc_) {}
    std::string name;
    std::vector<FuncArgs> args;
    Type return_type;
    Block* content=nullptr; // nullptr - function is declaration
    bool is_extern=false;
};

struct Program {
    std::vector<Decl*> decls;
};

void printProgram(const Program& program, std::ostream& out);

}
