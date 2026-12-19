#include "parser/ast.hpp"
#include <format>
#include <iostream>
#include <string>

namespace parser::ast {

static const char* typeName(Types type) {
    switch (type) {
        case Types::UNRESOLVED: return "UNRESOLVED";
        case Types::STRING:     return "STRING";
        case Types::INT:        return "INT";
        case Types::VOID:       return "VOID";
        case Types::BOOL:       return "BOOL";
        case Types::FLOAT:       return "FLOAT";
    }
    return "?";
}

static std::string typeName(Type type) {
    return std::string(typeName(type.base)) + (type.is_array ? "[]" : "");
}

static const char* opName(Op op) {
    switch (op) {
        case Op::AND:       return "AND";
        case Op::OR:        return "OR";
        case Op::ADD:       return "ADD";
        case Op::SUB:       return "SUB";
        case Op::MUL:       return "MUL";
        case Op::DIV:       return "DIV";
        case Op::EQUAL:     return "EQUAL";
        case Op::NOT_EQUAL: return "NOT_EQUAL";
        case Op::NEG:       return "NEG";
        case Op::NOT:       return "NOT";

        case Op::MORE:       return "MORE";
        case Op::LESS:       return "LESS";
        case Op::MORE_OR_EQUAL:       return "MORE OR EQUAL";
        case Op::LESS_OR_EQUAL:       return "LESS OR EQUAL";
    }
    return "?";
}

static const char* assignOpName(AssignOp op) {
    switch (op) {
        case AssignOp::ASSIGN:     return "ASSIGN";
        case AssignOp::ADD_ASSIGN: return "ADD_ASSIGN";
        case AssignOp::SUB_ASSIGN: return "SUB_ASSIGN";
        case AssignOp::MUL_ASSIGN: return "MUL_ASSIGN";
        case AssignOp::DIV_ASSIGN: return "DIV_ASSIGN";
    }
    return "?";
}
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wshadow"
#elif defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wshadow"
#endif
static void printNode(const Node* node, std::ostream& out, int indent = 0) {
    const std::string pad(static_cast<size_t>(indent), ' ');
    if (!node) {
        out << pad << "null\n";
        return;
    }

    out << pad << "@" << node->loc.line << ":" << node->loc.col << " ";

    if (auto n = dynamic_cast<const IntLit*>(node)) {
        out << "IntLit value=" << n->val
            << " type=" << typeName(n->type) << '\n';
    } else if (auto n = dynamic_cast<const FloatLit*>(node)) {
        out << "FloatLit value=" << n->val
            << " type=" << typeName(n->type) << '\n';
    } else if (auto n = dynamic_cast<const BoolLit*>(node)) {
        out << "BoolLit value=" << (n->val ? "true" : "false")
            << " type=" << typeName(n->type) << '\n';
    } else if (auto n = dynamic_cast<const StringLit*>(node)) {
        out << "StringLit value=" << std::format("{:?}", n->val)
            << " type=" << typeName(n->type) << '\n';
    } else if (auto n = dynamic_cast<const ArrayAllocExpr*>(node)) {
        out << "ArrayAllocExpr element_type=" << typeName(n->element_type)
            << " size=" << n->size << " type=" << typeName(n->type) << '\n';
    } else if (auto n = dynamic_cast<const ArrayIndexExpr*>(node)) {
        out << "ArrayIndexExpr type=" << typeName(n->type) << '\n';
        printNode(n->array, out, indent + 2);
        printNode(n->index, out, indent + 2);
    } else if (auto n = dynamic_cast<const BinExpr*>(node)) {
        out << "BinExpr op=" << opName(n->op)
            << " type=" << typeName(n->type) << '\n';
        printNode(n->lhs, out, indent + 2);
        printNode(n->rhs, out, indent + 2);
    } else if (auto n = dynamic_cast<const UnaryExpr*>(node)) {
        out << "UnaryExpr op=" << opName(n->op)
            << " type=" << typeName(n->type) << '\n';
        printNode(n->lhs, out, indent + 2);
    } else if (auto n = dynamic_cast<const VarRef*>(node)) {
        out << "VarRef name=\"" << n->name
            << "\" type=" << typeName(n->type) << '\n';
    } else if (auto n = dynamic_cast<const ExprFuncCall*>(node)) {
        out << "ExprFuncCall name=\"" << n->name
            << "\" type=" << typeName(n->type) << '\n';
        for (const Expr* arg : n->args)
            printNode(arg, out, indent + 2);
    } else if (auto n = dynamic_cast<const AssignExpr*>(node)) {
        out << "AssignExpr op=" << assignOpName(n->op)
            << " type=" << typeName(n->type) << '\n';
        printNode(n->lhs, out, indent + 2);
        printNode(n->value, out, indent + 2);
    } else if (dynamic_cast<const BreakStmt*>(node)) {
        out << "BreakStmt\n";
    } else if (dynamic_cast<const ContinueStmt*>(node)) {
        out << "ContinueStmt\n";
    } else if (auto n = dynamic_cast<const ReturnStmt*>(node)) {
        out << "ReturnStmt\n";
        printNode(n->val, out, indent + 2);
    } else if (auto n = dynamic_cast<const LocalVarDecl*>(node)) {
        out << "LocalVarDecl name=\"" << n->name
            << "\" type=" << typeName(n->type) << '\n';
        printNode(n->val, out, indent + 2);
    } else if (auto n = dynamic_cast<const Block*>(node)) {
        out << "Block\n";
        for (const Node* child : n->content)
            printNode(child, out, indent + 2);
    } else if (auto n = dynamic_cast<const IfStmt*>(node)) {
        out << "IfStmt\n";
        out << pad << "  Condition:\n";
        printNode(n->condition, out, indent + 4);
        out << pad << "  Then:\n";
        printNode(n->then_branch, out, indent + 4);
        if (n->else_branch) {
            out << pad << "  Else:\n";
            printNode(n->else_branch, out, indent + 4);
        }
    } else if (auto n = dynamic_cast<const WhileStmt*>(node)) {
        out << "WhileStmt\n";
        out << pad << "  Condition:\n";
        printNode(n->condition, out, indent + 4);
        out << pad << "  Body:\n";
        printNode(n->content, out, indent + 4);
    } else if (auto n = dynamic_cast<const ExprStmt*>(node)) {
        out << "ExprStmt\n";
        printNode(n->expr, out, indent + 2);
    } else if (auto n = dynamic_cast<const GlobalVarDecl*>(node)) {
        out << "GlobalVarDecl name=\"" << n->name
            << "\" type=" << typeName(n->type) << '\n';
        printNode(n->val, out, indent + 2);
    } else if (auto n = dynamic_cast<const FuncDecl*>(node)) {
        out << "FuncDecl name=\"" << n->name
            << "\" return_type=" << typeName(n->return_type)
            << " is_definition=" << (n->content != nullptr ? "true" : "false")
            << '\n';

        for (const auto& arg : n->args) {
            out << std::string(static_cast<size_t>(indent)+2, ' ')
                << "Arg name=\"" << arg.name
                << "\" type=" << typeName(arg.type)
                << " @" << arg.loc.line << ":" << arg.loc.col << '\n';
        }

        if (n->content)
            printNode(n->content, out, indent + 2);
    } else {
        out << "Unknown node\n";
    }
}
#if defined(__clang__)
#  pragma clang diagnostic pop
#elif defined(__GNUC__)
#  pragma GCC diagnostic pop
#endif

void printProgram(const Program& program, std::ostream& out) {
    out << "Program\n";
    for (const Decl* decl : program.decls)
        printNode(decl, out, 2);
}

} // namespace parser::ast
