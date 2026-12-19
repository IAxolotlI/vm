#include "sema/semantic.hpp"

namespace sema {

namespace ast = parser::ast;

std::optional<std::vector<SemaErr>> SemanticAnalyzer::analyze(ast::Program* prog) {
    m_errors.clear();
    m_table.clear();
    m_current_function = nullptr;
    m_loop_depth = 0;
    register_declarations(prog);
    if (!m_errors.empty()) return m_errors;

    analyze_global_initializers(prog);
    analyze_functions(prog);

    if (!m_errors.empty()) return m_errors;
    return std::nullopt;
}

void SemanticAnalyzer::register_declarations(ast::Program* prog) {
    for (auto decl : prog->decls) {
        if (auto global_var = dynamic_cast<ast::GlobalVarDecl*>(decl)) {
            if (global_var->is_extern && global_var->val) {
                m_errors.push_back(err_extern_initializer(global_var->loc));
            }
            reg_var_decl({global_var->name, global_var->type, global_var->loc});
        } else if (auto func = dynamic_cast<ast::FuncDecl*>(decl)) {
            reg_func_decl(func);
        } else {
            throw err_unexpected_declaration(decl->loc);
        }
    }
}

void SemanticAnalyzer::reg_var_decl(const VariableSymbol& var) {
    auto ec = m_table.add_variable(var);
    if (ec == SymbolTableEC::Ok) return;

    auto prev = m_table.get_variable(var.name);
    m_errors.push_back(err_duplicate_decl(prev->decl_loc, var.decl_loc, var.name));
}

void SemanticAnalyzer::reg_func_decl(ast::FuncDecl* decl) {
    if (decl->is_extern && decl->content) {
        m_errors.push_back(err_extern_body(decl->loc));
        return;
    }
    auto ec = m_table.add_function(FunctionSymbol{*decl});
    if (ec == SymbolTableEC::Ok) return;

    auto prev = m_table.get_function(decl->name);
    if (ec == SymbolTableEC::AlreadyDefined) {
        auto loc = prev->definition.value_or(prev->decl_loc);
        m_errors.push_back(err_duplicate_decl(loc, decl->loc, decl->name));
        return;
    }

    m_errors.push_back(err_decl_defn_mismatch(prev->decl_loc, decl->loc, prev->name, ec));
}

void SemanticAnalyzer::analyze_global_initializers(ast::Program* prog) {
    for (auto decl : prog->decls) {
        auto var = dynamic_cast<ast::GlobalVarDecl*>(decl);
        if (var && var->val) check_type(var->val, var->type, err_global_initializer_type);
    }
}

void SemanticAnalyzer::analyze_functions(ast::Program* prog) {
    for (auto decl : prog->decls) {
        auto func = dynamic_cast<ast::FuncDecl*>(decl);
        if (!func) continue;
        auto symbol = m_table.get_function(func->name);
        if (!func->is_extern && !symbol->definition) {
            m_errors.push_back(err_missing_definition(func->loc, func->name));
        }
        if (func->is_extern && symbol->definition) {
            m_errors.push_back(err_extern_definition(func->loc, func->name));
        }
        analyze_function(func);
    }
}

void SemanticAnalyzer::analyze_function(ast::FuncDecl* func) {
    m_current_function = func;
    m_table.descend_level();
    for (const auto& arg : func->args) {
        reg_var_decl({arg.name, arg.type, arg.loc});
    }
    if (func->content) {
        auto flow = analyze_block(func->content);
        if (flow.can_reach_end && func->return_type != ast::Types::VOID) {
            m_errors.push_back(err_missing_return(func->loc, func->name));
        }
    }
    m_table.ascend_level();
    m_current_function = nullptr;
}

Flow SemanticAnalyzer::analyze_block(ast::Block* block) {
    Flow flow;
    for (auto stmt : block->content) {
        auto next = analyze_stmt(stmt); // analyze statements even if they are unreachable
        if (!flow.can_reach_end) continue;
        flow.can_break = flow.can_break || next.can_break;
        flow.can_reach_end = next.can_reach_end;
    }
    return flow;
}

Flow SemanticAnalyzer::analyze_stmt(ast::Stmt* stmt) {
    if (auto var = dynamic_cast<ast::LocalVarDecl*>(stmt)) {
        if (var->val) check_type(var->val, var->type, err_local_initializer_type);
        reg_var_decl({var->name, var->type, var->loc});
    } else if (auto block = dynamic_cast<ast::Block*>(stmt)) {
        m_table.descend_level();
        auto flow = analyze_block(block);
        m_table.ascend_level();
        return flow;
    } else if (auto cond = dynamic_cast<ast::IfStmt*>(stmt)) {
        return analyze_if_stmt(cond);
    } else if (auto loop = dynamic_cast<ast::WhileStmt*>(stmt)) {
        return analyze_while_stmt(loop);
    } else if (auto ret = dynamic_cast<ast::ReturnStmt*>(stmt)) {
        analyze_return_stmt(ret);
        return {.can_reach_end=false};
    } else if (auto stop = dynamic_cast<ast::BreakStmt*>(stmt)) {
        analyze_break_stmt(stop);
        return {.can_reach_end=false, .can_break=true};
    } else if (auto skip = dynamic_cast<ast::ContinueStmt*>(stmt)) {
        analyze_continue_stmt(skip);
        return {.can_reach_end=false};
    } else if (auto expr = dynamic_cast<ast::ExprStmt*>(stmt)) {
        analyze_expr(expr->expr);
    } else {
        throw err_unexpected_statement(stmt->loc);
    }
    return {};
}

Flow SemanticAnalyzer::analyze_branch(ast::Stmt* stmt) {
    if (!dynamic_cast<ast::LocalVarDecl*>(stmt)) return analyze_stmt(stmt);
    m_table.descend_level();
    auto flow = analyze_stmt(stmt);
    m_table.ascend_level();
    return flow;
}

Flow SemanticAnalyzer::analyze_if_stmt(ast::IfStmt* stmt) {
    check_type(stmt->condition, ast::Types::BOOL, err_if_condition_type);
    auto then_flow = analyze_branch(stmt->then_branch);
    Flow else_flow;
    if (stmt->else_branch) else_flow = analyze_branch(stmt->else_branch);

    if (auto cond = dynamic_cast<ast::BoolLit*>(stmt->condition)) {
        return cond->val ? then_flow : else_flow;
    }
    return {then_flow.can_reach_end || else_flow.can_reach_end,
            then_flow.can_break || else_flow.can_break};
}

Flow SemanticAnalyzer::analyze_while_stmt(ast::WhileStmt* stmt) {
    check_type(stmt->condition, ast::Types::BOOL, err_while_condition_type);
    ++m_loop_depth;
    auto body = analyze_branch(stmt->content);
    --m_loop_depth;

    auto cond = dynamic_cast<ast::BoolLit*>(stmt->condition);
    return {.can_reach_end=!cond || !cond->val || body.can_break};
}

void SemanticAnalyzer::analyze_return_stmt(ast::ReturnStmt* stmt) {
    auto type = m_current_function->return_type;
    if (type == ast::Types::VOID) {
        if (stmt->val) {
            analyze_expr(stmt->val);
            m_errors.push_back(err_unexpected_return(stmt->loc));
        }
    } else if (!stmt->val) {
        m_errors.push_back(err_missing_return_value(stmt->loc));
    } else {
        check_type(stmt->val, type, err_return_type);
    }
}

void SemanticAnalyzer::analyze_break_stmt(ast::BreakStmt* stmt) {
    if (!m_loop_depth) m_errors.push_back(err_break_outside_loop(stmt->loc));
}

void SemanticAnalyzer::analyze_continue_stmt(ast::ContinueStmt* stmt) {
    if (!m_loop_depth) m_errors.push_back(err_continue_outside_loop(stmt->loc));
}

void SemanticAnalyzer::check_type(ast::Expr* expr, ast::Type expected, SemaErr (*error)(ast::Location)) {
    auto type = analyze_expr(expr);
    if (type.base == ast::Types::UNRESOLVED || type == expected) return;
    m_errors.push_back(error(expr->loc));
}

} // namespace sema
