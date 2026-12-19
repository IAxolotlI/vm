//AI
#include "sema/semantic.hpp"

namespace sema {

namespace ast = parser::ast;
using ast::Type;
using ast::Types;
using ast::Op;

static constexpr int64_t int_limit = 1LL << 47;

static bool is_numeric(Type type) {
    return type == Types::INT || type == Types::FLOAT;
}

Type SemanticAnalyzer::analyze_expr(ast::Expr* expr) {
    Type type;
    if (auto literal = dynamic_cast<ast::IntLit*>(expr)) {
        if (literal->val < -int_limit || literal->val >= int_limit) {
            m_errors.push_back(err_int_range(expr->loc));
        } else {
            type = Types::INT;
        }
    } else if (dynamic_cast<ast::FloatLit*>(expr)) {
        type = Types::FLOAT;
    } else if (dynamic_cast<ast::BoolLit*>(expr)) {
        type = Types::BOOL;
    } else if (dynamic_cast<ast::StringLit*>(expr)) {
        type = Types::STRING;
    } else if (auto ref = dynamic_cast<ast::VarRef*>(expr)) {
        auto var = m_table.get_variable(ref->name);
        if (var) type = var->type;
        else m_errors.push_back(err_undefined_var(ref->loc, ref->name));
    } else if (auto binary = dynamic_cast<ast::BinExpr*>(expr)) {
        type = analyze_bin_expr(binary);
    } else if (auto unary = dynamic_cast<ast::UnaryExpr*>(expr)) {
        type = analyze_unary_expr(unary);
    } else if (auto assign = dynamic_cast<ast::AssignExpr*>(expr)) {
        type = analyze_assign_expr(assign);
    } else if (auto call = dynamic_cast<ast::ExprFuncCall*>(expr)) {
        type = analyze_func_call(call);
    } else if (auto alloc = dynamic_cast<ast::ArrayAllocExpr*>(expr)) {
        // The VM stores the payload size in bytes in a uint32_t.
        if (!alloc->size || alloc->size > UINT32_MAX / sizeof(uint64_t)) {
            m_errors.push_back(err_array_size(alloc->loc));
        } else {
            type = {alloc->element_type, true};
        }
    } else if (auto index = dynamic_cast<ast::ArrayIndexExpr*>(expr)) {
        type = analyze_array_index(index);
    } else {
        throw err_unexpected_expression(expr->loc);
    }

    expr->type = type;
    return type;
}

Type SemanticAnalyzer::analyze_bin_expr(ast::BinExpr* expr) {
    auto lhs = analyze_expr(expr->lhs);
    auto rhs = analyze_expr(expr->rhs);
    if (lhs == Types::UNRESOLVED || rhs == Types::UNRESOLVED) return {};

    if (lhs == rhs) {
        switch (expr->op) {
            case Op::ADD:
            case Op::SUB:
            case Op::MUL:
            case Op::DIV:
                if (is_numeric(lhs)) return lhs;
                break;
            case Op::MORE:
            case Op::LESS:
            case Op::MORE_OR_EQUAL:
            case Op::LESS_OR_EQUAL:
                if (is_numeric(lhs)) return Types::BOOL;
                break;
            case Op::EQUAL:
            case Op::NOT_EQUAL:
                if (!lhs.is_array && lhs != Types::VOID) return Types::BOOL;
                break;
            case Op::AND:
            case Op::OR:
                if (lhs == Types::BOOL) return Types::BOOL;
                break;
            default:
                throw err_unexpected_expression(expr->loc);
        }
    }
    m_errors.push_back(err_binary_operands(expr->loc, lhs, rhs));
    return {};
}

Type SemanticAnalyzer::analyze_unary_expr(ast::UnaryExpr* expr) {
    // The parser represents the smallest signed integer as NEG(2^47).
    if (expr->op == Op::NEG) {
        auto literal = dynamic_cast<ast::IntLit*>(expr->lhs);
        if (literal && literal->val == int_limit) {
            literal->type = Types::INT;
            return Types::INT;
        }
    }
    auto type = analyze_expr(expr->lhs);
    if (type == Types::UNRESOLVED) return {};
    if (expr->op == Op::NEG && is_numeric(type)) return type;
    if (expr->op == Op::NOT && type == Types::BOOL) return type;
    m_errors.push_back(err_unary_operand(expr->loc, expr->op, type));
    return {};
}

Type SemanticAnalyzer::analyze_assign_expr(ast::AssignExpr* expr) {
    auto lhs = analyze_expr(expr->lhs);
    auto rhs = analyze_expr(expr->value);
    if (!dynamic_cast<ast::VarRef*>(expr->lhs) && !dynamic_cast<ast::ArrayIndexExpr*>(expr->lhs)) {
        m_errors.push_back(err_assignment_target(expr->loc));
        return {};
    }
    if (lhs == Types::UNRESOLVED || rhs == Types::UNRESOLVED) return {};
    if (lhs != rhs) {
        m_errors.push_back(err_assignment_type(expr->loc, lhs, rhs));
        return {};
    }
    if (expr->op != ast::AssignOp::ASSIGN && !is_numeric(lhs)) {
        m_errors.push_back(err_compound_assignment(expr->loc));
        return {};
    }
    return lhs;
}

Type SemanticAnalyzer::analyze_array_index(ast::ArrayIndexExpr* expr) {
    auto array = analyze_expr(expr->array);
    auto index = analyze_expr(expr->index);
    if (array != Types::UNRESOLVED && !array.is_array) {
        m_errors.push_back(err_not_array(expr->array->loc));
    }
    if (index != Types::UNRESOLVED && index != Types::INT) {
        m_errors.push_back(err_index_type(expr->index->loc));
    }
    if (!array.is_array || index != Types::INT) return {};
    return array.base;
}

Type SemanticAnalyzer::analyze_func_call(ast::ExprFuncCall* expr) {
    auto func = m_table.get_function(expr->name);
    bool valid = true;
    for (auto arg : expr->args) {
        if (analyze_expr(arg) == Types::UNRESOLVED) valid = false;
    }

    if (!func && expr->name != "len" && expr->name != "print") {
        m_errors.push_back(err_undefined_func(expr->loc, expr->name));
        return {};
    }
    size_t expected = func ? func->args.size() : 1;
    if (expr->args.size() != expected) {
        m_errors.push_back(err_arg_count(expr->loc, expr->name, expected, expr->args.size()));
        return {};
    }

    if (!func) {
        if (!valid) return {};
        auto arg = expr->args.front();
        if (expr->name == "len") {
            if (arg->type.is_array) return Types::INT;
            m_errors.push_back(err_len_argument(arg->loc));
        } else {
            if (!arg->type.is_array && arg->type != Types::VOID) return Types::VOID;
            m_errors.push_back(err_print_argument(arg->loc));
        }
        return {};
    }

    for (size_t i=0; i<expected; ++i) {
        auto arg = expr->args[i];
        if (arg->type == Types::UNRESOLVED || arg->type == func->args[i].type) continue;
        m_errors.push_back(err_arg_type(arg->loc, func->name, i+1, func->args[i].type, arg->type));
        valid = false;
    }
    return valid ? func->ret_type : Type{};
}

} // namespace sema
