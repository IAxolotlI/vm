#pragma once
#include "parser/ast.hpp"
#include <expected>
#include <map>
#include <vector>
#include <algorithm>
#include <string_view>
#include <unordered_map>

namespace codegen {

using namespace parser::ast;

struct CodegenErr {
    Location loc;
    std::string message;
};

std::expected<std::string, CodegenErr> generate(const Program& prog);

class CodeGenerator {
public:
    std::string generate_program(const Program& prog);
private:
    void reset();
    std::string generate_function(const FuncDecl& func);
    std::string generate_stmt(const Stmt* stmt, std::string_view return_label);
    std::string generate_expr(const Expr* expr, int dst);

    std::string clear_arrays(size_t first) const;
    std::string generate_branch(const Stmt* stmt, std::string_view return_label);
    std::string generate_call(const ExprFuncCall& expr, int dst);
    std::string generate_assign(const AssignExpr& expr, int dst);
    std::string generate_array(const ArrayAllocExpr& expr, int dst);
    std::string load_string(int dst, const std::string& value);
    std::string generate_unary(const UnaryExpr& expr, int dst);
    std::string generate_binary(const BinExpr& expr, int dst);
    std::string generate_string_comparison(const BinExpr& expr, int dst, int rhs);
    std::string generate_float_comparison(Op op, int dst, int rhs, int tmp);

    int allocate(Location loc) {
        if (m_next_reg >= 254) throw CodegenErr{loc, "Out of registers (r9..r253)"};
        m_max_used_reg = std::max(m_max_used_reg, m_next_reg);
        return m_next_reg++;
    }

    struct Loop {
        std::string condition;
        std::string end;
        size_t array_count;
    };
    std::vector<Loop> m_loops;
    std::vector<int> m_array_regs;
    std::unordered_map<std::string, const FuncDecl*> m_functions;
    std::map<std::string, std::string> m_strings;
    size_t m_label=0;
    int m_next_reg=9;
    int m_max_used_reg=8;
    std::unordered_map<std::string, int> m_local_vars;
};

}
