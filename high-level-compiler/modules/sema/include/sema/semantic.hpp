#pragma once
#include "sema/errors.hpp"
#include "sema/symbol_table.hpp"
#include "parser/ast.hpp"
#include <optional>

namespace sema {

struct Flow {
    bool can_reach_end=true;
    bool can_break=false;
};

class SemanticAnalyzer {
public:
    SemanticAnalyzer() = default;
    std::optional<std::vector<SemaErr>> analyze(parser::ast::Program* prog);
private:
    void register_declarations(parser::ast::Program* prog);
    void reg_func_decl(parser::ast::FuncDecl* decl);
    void reg_var_decl(const VariableSymbol& var);

    void analyze_global_initializers(parser::ast::Program* prog);
    void analyze_functions(parser::ast::Program* prog);
    void analyze_function(parser::ast::FuncDecl* func);

    Flow analyze_block(parser::ast::Block* block);
    Flow analyze_stmt(parser::ast::Stmt* stmt);
    Flow analyze_branch(parser::ast::Stmt* stmt);
    Flow analyze_if_stmt(parser::ast::IfStmt* stmt);
    Flow analyze_while_stmt(parser::ast::WhileStmt* stmt);
    void analyze_return_stmt(parser::ast::ReturnStmt* stmt);
    void analyze_break_stmt(parser::ast::BreakStmt* stmt);
    void analyze_continue_stmt(parser::ast::ContinueStmt* stmt);

    parser::ast::Type analyze_expr(parser::ast::Expr* expr);

    //AI
    parser::ast::Type analyze_bin_expr(parser::ast::BinExpr* expr);
    parser::ast::Type analyze_unary_expr(parser::ast::UnaryExpr* expr);
    parser::ast::Type analyze_assign_expr(parser::ast::AssignExpr* expr);
    parser::ast::Type analyze_func_call(parser::ast::ExprFuncCall* expr);
    parser::ast::Type analyze_array_index(parser::ast::ArrayIndexExpr* expr);

    void check_type(parser::ast::Expr* expr, parser::ast::Type expected, SemaErr (*error)(parser::ast::Location));

    // context
    const parser::ast::FuncDecl* m_current_function=nullptr;
    size_t m_loop_depth=0;

    std::vector<SemaErr> m_errors;
    SymbolTable m_table;
};

} // namespace sema
