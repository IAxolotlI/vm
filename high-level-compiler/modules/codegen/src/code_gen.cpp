#include "codegen/code_gen.hpp"
#include <format>
#include <utility>

namespace codegen {

template<typename... Args>
static std::string instruction(std::format_string<Args...> fmt, Args&&... args) {
    return "    " + std::format(fmt, std::forward<Args>(args)...) + '\n';
}

static std::string label(std::string_view name) {
    return std::format("{}:\n", name);
}

std::expected<std::string, CodegenErr> generate(const Program& prog) {
    try {
        return CodeGenerator{}.generate_program(prog);
    } catch (const CodegenErr& err) {
        return std::unexpected(err);
    }
}

static std::string escape_string(std::string_view value) {
    std::string result;
    for (char c : value) {
        if (c >= ' ' && c <= '~' && c != '"' && c != '\\') result += c;
        else result += std::format("\\x{:02x}", static_cast<unsigned char>(c));
    }
    return result;
}

std::string CodeGenerator::generate_program(const Program& prog) {
    m_label = 0;
    m_functions.clear();
    m_strings.clear();
    bool has_main = false;
    for (auto decl : prog.decls) {
        auto func = dynamic_cast<const FuncDecl*>(decl);
        if (!func) throw CodegenErr{decl->loc, "Global variables are not supported"};
        if (func->args.size() > 8) throw CodegenErr{func->loc, "At most eight parameters are supported"};
        m_functions.emplace(func->name, func);
        if (func->name == "main" && func->content) {
            if (!func->args.empty()) throw CodegenErr{func->loc, "main must take no arguments"};
            has_main = true;
        }
    }

    std::string code;
    if (has_main) code = label("start") + instruction("call main") + instruction("halt");
    for (auto decl : prog.decls) {
        auto func = static_cast<const FuncDecl*>(decl);
        if (has_main && func->name == "start") {
            throw CodegenErr{func->loc, "Function start conflicts with the program entry point"};
        }
        if (func->content) code += generate_function(*func);
    }
    for (const auto& [value, name] : m_strings) {
        code += std::format("{}: .string \"{}\"\n", name, escape_string(value));
    }
    return code;
}

void CodeGenerator::reset() {
    m_next_reg = 9;
    m_max_used_reg = 8;
    m_local_vars.clear();
    m_loops.clear();
    m_array_regs.clear();
}

std::string CodeGenerator::generate_function(const FuncDecl& func) {
    reset();
    auto return_label = "_return_" + func.name;
    std::string body;
    int src = 1;
    for (const auto& arg : func.args) {
        int dst = allocate(arg.loc);
        m_local_vars.emplace(arg.name, dst);
        body += instruction("mov r{}, r{}", dst, src);
        if (arg.type.is_array) body += instruction("load_i r{}, 0", src);
        ++src;
    }
    for (auto stmt : func.content->content) body += generate_stmt(stmt, return_label);

    auto code = "\n" + label(func.name);
    for (int i=9; i<=m_max_used_reg; ++i) code += instruction("push r{}", i);
    code += body;
    code += label(return_label);
    for (int i=m_max_used_reg; i>=9; --i) code += instruction("pop r{}", i);
    code += instruction("ret");
    return code;
}

std::string CodeGenerator::clear_arrays(size_t first) const {
    std::string code;
    for (size_t i=first; i<m_array_regs.size(); ++i) {
        code += instruction("load_i r{}, 0", m_array_regs[i]);
    }
    return code;
}

std::string CodeGenerator::generate_branch(const Stmt* stmt, std::string_view return_label) {
    int saved = m_next_reg;
    size_t array_count = m_array_regs.size();
    std::string code;
    if (auto block = dynamic_cast<const Block*>(stmt)) {
        for (auto child : block->content) code += generate_stmt(child, return_label);
    } else {
        code = generate_stmt(stmt, return_label);
    }
    code += clear_arrays(array_count);
    m_array_regs.resize(array_count);
    std::erase_if(m_local_vars, [saved](const auto& var) { return var.second >= saved; });
    m_next_reg = saved;
    return code;
}

std::string CodeGenerator::generate_stmt(const Stmt* stmt, std::string_view return_label) {
    std::string code;
    if (dynamic_cast<const Block*>(stmt)) {
        return generate_branch(stmt, return_label);
    } else if (auto var = dynamic_cast<const LocalVarDecl*>(stmt)) {
        int dst = allocate(var->loc);
        code += generate_expr(var->val, dst);
        m_local_vars.emplace(var->name, dst);
        if (var->type.is_array) m_array_regs.push_back(dst);
    } else if (auto expr = dynamic_cast<const ExprStmt*>(stmt)) {
        code += generate_expr(expr->expr, 0);
        if (expr->expr->type.is_array) code += instruction("load_i r0, 0");
    } else if (auto ret = dynamic_cast<const ReturnStmt*>(stmt)) {
        if (ret->val) code += generate_expr(ret->val, 0);
        code += instruction("jmp {}", return_label);
    } else if (auto cond = dynamic_cast<const IfStmt*>(stmt)) {
        auto other = std::format("_else_{}", m_label++);
        auto end = std::format("_endif_{}", m_label++);
        code += generate_expr(cond->condition, 0);
        code += instruction("jz r0, {}", other);
        code += generate_branch(cond->then_branch, return_label);
        if (cond->else_branch) code += instruction("jmp {}", end);
        code += label(other);
        if (cond->else_branch) {
            code += generate_branch(cond->else_branch, return_label);
            code += label(end);
        }
    } else if (auto loop = dynamic_cast<const WhileStmt*>(stmt)) {
        auto id = m_label++;
        Loop targets{std::format("_while_{}", id), std::format("_endwhile_{}", id), m_array_regs.size()};
        m_loops.push_back(targets);
        code += label(targets.condition);
        code += generate_expr(loop->condition, 0);
        code += instruction("jz r0, {}", targets.end);
        code += generate_branch(loop->content, return_label);
        code += instruction("jmp {}", targets.condition);
        code += label(targets.end);
        m_loops.pop_back();
    } else if (dynamic_cast<const BreakStmt*>(stmt)) {
        code += clear_arrays(m_loops.back().array_count);
        code += instruction("jmp {}", m_loops.back().end);
    } else if (dynamic_cast<const ContinueStmt*>(stmt)) {
        code += clear_arrays(m_loops.back().array_count);
        code += instruction("jmp {}", m_loops.back().condition);
    } else {
        throw CodegenErr{stmt->loc, "Unsupported statement"};
    }
    return code;
}

std::string CodeGenerator::generate_expr(const Expr* expr, int dst) {
    if (auto literal = dynamic_cast<const IntLit*>(expr)) {
        return instruction("load_i r{}, {}", dst, literal->val);
    }
    if (auto literal = dynamic_cast<const FloatLit*>(expr)) {
        return instruction("load_f r{}, {:.17e}", dst, literal->val);
    }
    if (auto literal = dynamic_cast<const BoolLit*>(expr)) {
        return instruction("load_i r{}, {}", dst, int(literal->val));
    }
    if (auto var = dynamic_cast<const VarRef*>(expr)) {
        auto found = m_local_vars.find(var->name);
        if (found == m_local_vars.end()) throw CodegenErr{var->loc, "No register for variable " + var->name};
        return instruction("mov r{}, r{}", dst, found->second);
    }
    if (auto str = dynamic_cast<const StringLit*>(expr)) {
        if (str->val.contains('\0')) throw CodegenErr{str->loc, "Embedded null bytes are unsupported"};
        return load_string(dst, str->val);
    }
    if (auto index = dynamic_cast<const ArrayIndexExpr*>(expr)) {
        auto code = generate_expr(index->array, dst);
        int idx = allocate(index->loc);
        code += generate_expr(index->index, idx);
        code += instruction("arr_get r{}, r{}, r{}", dst, dst, idx);
        m_next_reg = idx;
        return code;
    }
    if (auto array = dynamic_cast<const ArrayAllocExpr*>(expr)) return generate_array(*array, dst);
    if (auto assign = dynamic_cast<const AssignExpr*>(expr)) return generate_assign(*assign, dst);
    if (auto call = dynamic_cast<const ExprFuncCall*>(expr)) return generate_call(*call, dst);
    if (auto unary = dynamic_cast<const UnaryExpr*>(expr)) return generate_unary(*unary, dst);
    if (auto binary = dynamic_cast<const BinExpr*>(expr)) return generate_binary(*binary, dst);
    throw CodegenErr{expr->loc, "Unsupported expression"};
}

std::string CodeGenerator::generate_unary(const UnaryExpr& expr, int dst) {
    auto code = generate_expr(expr.lhs, dst);
    int tmp = allocate(expr.loc);
    if (expr.op == Op::NOT) {
        code += instruction("load_i r{}, 1", tmp);
        code += instruction("sub_i r{}, r{}, r{}", dst, tmp, dst);
    } else if (expr.type == Types::FLOAT) {
        code += instruction("load_f r{}, -1.0", tmp);
        code += instruction("mul_f r{}, r{}, r{}", dst, dst, tmp);
    } else {
        code += instruction("load_i r{}, 0", tmp);
        code += instruction("sub_i r{}, r{}, r{}", dst, tmp, dst);
    }
    m_next_reg = tmp;
    return code;
}

std::string CodeGenerator::generate_binary(const BinExpr& expr, int dst) {
    auto code = generate_expr(expr.lhs, dst);
    if (expr.op == Op::AND || expr.op == Op::OR) {
        auto end = std::format("_logic_end_{}", m_label++);
        auto jump = expr.op == Op::AND ? "jz" : "jnz";
        code += instruction("{} r{}, {}", jump, dst, end);
        code += generate_expr(expr.rhs, dst);
        return code + label(end);
    }

    int rhs = allocate(expr.rhs->loc);
    code += generate_expr(expr.rhs, rhs);
    auto type = expr.lhs->type;
    char suffix = type == Types::FLOAT ? 'f' : 'i';
    switch (expr.op) {
        case Op::ADD:
            code += instruction("add_{} r{}, r{}, r{}", suffix, dst, dst, rhs);
            break;
        case Op::SUB:
            code += instruction("sub_{} r{}, r{}, r{}", suffix, dst, dst, rhs);
            break;
        case Op::MUL:
            code += instruction("mul_{} r{}, r{}, r{}", suffix, dst, dst, rhs);
            break;
        case Op::DIV:
            code += instruction("div_{} r{}, r{}, r{}", suffix, dst, dst, rhs);
            break;
        case Op::MORE:
            code += instruction("cmp_lt_{} r{}, r{}, r{}", suffix, dst, dst, rhs);
            break;
        case Op::LESS:
            code += instruction("cmp_lt_{} r{}, r{}, r{}", suffix, dst, rhs, dst);
            break;
        case Op::MORE_OR_EQUAL:
        case Op::LESS_OR_EQUAL:
        case Op::EQUAL:
        case Op::NOT_EQUAL: {
            if (type == Types::STRING) {
                code += generate_string_comparison(expr, dst, rhs);
                break;
            }
            if (type == Types::FLOAT) {
                code += generate_float_comparison(expr.op, dst, rhs, allocate(expr.loc));
                break;
            }
            if (expr.op == Op::EQUAL || expr.op == Op::NOT_EQUAL) {
                auto end = std::format("_compare_end_{}", m_label++);
                code += instruction("sub_i r{}, r{}, r{}", dst, dst, rhs);
                code += instruction("jz r{}, {}", dst, end);
                code += instruction("load_i r{}, 1", dst);
                code += label(end);
                if (expr.op == Op::NOT_EQUAL) break;
            } else if (expr.op == Op::MORE_OR_EQUAL) {
                code += instruction("cmp_lt_i r{}, r{}, r{}", dst, rhs, dst);
            } else {
                code += instruction("cmp_lt_i r{}, r{}, r{}", dst, dst, rhs);
            }
            code += instruction("load_i r{}, 1", rhs);
            code += instruction("sub_i r{}, r{}, r{}", dst, rhs, dst);
            break;
        }
        default:
            throw CodegenErr{expr.loc, "Unsupported binary operator"};
    }
    m_next_reg = rhs;
    return code;
}

std::string CodeGenerator::generate_string_comparison(const BinExpr& expr, int dst, int rhs) {
    int index = allocate(expr.loc);
    int left = allocate(expr.loc);
    int right = allocate(expr.loc);
    auto id = m_label++;
    auto loop = std::format("_strcmp_{}", id);
    auto different = std::format("_different_{}", id);
    auto end = std::format("_strcmp_end_{}", id);

    auto code = instruction("load_i r{}, -1", index);
    code += label(loop);
    code += instruction("load_i r{}, 1", left);
    code += instruction("add_i r{}, r{}, r{}", index, index, left);
    code += instruction("data_get r{}, r{}, r{}", left, dst, index);
    code += instruction("data_get r{}, r{}, r{}", right, rhs, index);
    code += instruction("sub_i r{}, r{}, r{}", right, left, right);
    code += instruction("jnz r{}, {}", right, different);
    code += instruction("jnz r{}, {}", left, loop);
    code += instruction("load_i r{}, {}", dst, int(expr.op == Op::EQUAL));
    code += instruction("jmp {}", end);
    code += label(different);
    code += instruction("load_i r{}, {}", dst, int(expr.op == Op::NOT_EQUAL));
    return code + label(end);
}

std::string CodeGenerator::generate_float_comparison(Op op, int dst, int rhs, int tmp) {
    auto fail = std::format("_compare_fail_{}", m_label++);
    auto end = std::format("_compare_end_{}", m_label++);
    std::string code;
    if (op != Op::MORE_OR_EQUAL) {
        code += instruction("cmp_lt_f r{}, r{}, r{}", tmp, dst, rhs);
        code += instruction("jnz r{}, {}", tmp, fail);
    }
    if (op != Op::LESS_OR_EQUAL) {
        code += instruction("cmp_lt_f r{}, r{}, r{}", tmp, rhs, dst);
        code += instruction("jnz r{}, {}", tmp, fail);
    }

    for (int reg : {dst, rhs}) {
        auto ordered = std::format("_ordered_{}", m_label++);
        code += instruction("load_f r{}, 1.0", tmp);
        code += instruction("cmp_lt_f r{}, r{}, r{}", tmp, reg, tmp);
        code += instruction("jnz r{}, {}", tmp, ordered);
        code += instruction("load_f r{}, 0.0", tmp);
        code += instruction("cmp_lt_f r{}, r{}, r{}", tmp, tmp, reg);
        code += instruction("jz r{}, {}", tmp, fail);
        code += label(ordered);
    }
    code += instruction("load_i r{}, {}", dst, int(op != Op::NOT_EQUAL));
    code += instruction("jmp {}", end);
    code += label(fail);
    code += instruction("load_i r{}, {}", dst, int(op == Op::NOT_EQUAL));
    return code + label(end);
}

std::string CodeGenerator::generate_call(const ExprFuncCall& expr, int dst) {
    auto func = m_functions.find(expr.name);
    if (func == m_functions.end()) {
        auto arg = expr.args.front();
        auto code = generate_expr(arg, dst);
        if (expr.name == "len") return code + instruction("arr_len r{}, r{}", dst, dst);
        auto op = arg->type == Types::STRING ? "print_str" :
                  arg->type == Types::FLOAT ? "print_f" : "print_i";
        return code + instruction("{} r{}", op, dst);
    }

    int first = m_next_reg;
    std::string code;
    for (auto arg : expr.args) code += generate_expr(arg, allocate(arg->loc));
    int src = first;
    int dst_arg = 1;
    for (auto arg : expr.args) {
        code += instruction("mov r{}, r{}", dst_arg, src);
        if (arg->type.is_array) code += instruction("load_i r{}, 0", src);
        ++src;
        ++dst_arg;
    }
    m_next_reg = first;

    if (dst != 0) code += instruction("push r0");
    code += instruction("call {}", expr.name);
    if (func->second->is_extern) {
        int reg = 1;
        for (auto arg : expr.args) {
            if (arg->type.is_array) code += instruction("load_i r{}, 0", reg);
            ++reg;
        }
    }
    if (dst != 0) {
        if (expr.type != Types::VOID) code += instruction("mov r{}, r0", dst);
        code += instruction("pop r0");
    }
    return code;
}

std::string CodeGenerator::load_string(int dst, const std::string& value) {
    auto [it, inserted] = m_strings.try_emplace(value);
    if (inserted) it->second = std::format("_str_{}", m_strings.size());
    return instruction("load_addr r{}, {}", dst, it->second);
}

std::string CodeGenerator::generate_array(const ArrayAllocExpr& expr, int dst) {
    int index = allocate(expr.loc);
    int one = allocate(expr.loc);
    int value = allocate(expr.loc);
    auto loop = std::format("_init_{}", m_label++);
    auto code = instruction("new_array r{}, {}", dst, expr.size);
    code += instruction("load_i r{}, {}", index, expr.size);
    code += instruction("load_i r{}, 1", one);
    if (expr.element_type == Types::STRING) code += load_string(value, "");
    else if (expr.element_type == Types::FLOAT) code += instruction("load_f r{}, 0.0", value);
    else code += instruction("load_i r{}, 0", value);
    code += label(loop);
    code += instruction("sub_i r{}, r{}, r{}", index, index, one);
    code += instruction("arr_set r{}, r{}, r{}", dst, index, value);
    code += instruction("jnz r{}, {}", index, loop);
    m_next_reg = index;
    return code;
}

std::string CodeGenerator::generate_assign(const AssignExpr& expr, int dst) {
    int saved = m_next_reg;
    auto var = dynamic_cast<const VarRef*>(expr.lhs);
    int array = 0, index = 0;
    std::string code;

    if (!var) {
        auto target = static_cast<const ArrayIndexExpr*>(expr.lhs);
        array = allocate(target->loc);
        code += generate_expr(target->array, array);
        index = allocate(target->index->loc);
        code += generate_expr(target->index, index);
    }

    if (expr.op == AssignOp::ASSIGN) {
        if (var && dynamic_cast<const ArrayAllocExpr*>(expr.value)) {
            code += instruction("load_i r{}, 0", m_local_vars.at(var->name));
        }
        code += generate_expr(expr.value, dst);
    } else {
        if (var) code += instruction("mov r{}, r{}", dst, m_local_vars.at(var->name));
        else code += instruction("arr_get r{}, r{}, r{}", dst, array, index);

        int rhs = allocate(expr.value->loc);
        code += generate_expr(expr.value, rhs);
        auto op = expr.op == AssignOp::ADD_ASSIGN ? "add" :
                  expr.op == AssignOp::SUB_ASSIGN ? "sub" :
                  expr.op == AssignOp::MUL_ASSIGN ? "mul" : "div";
        char suffix = expr.type == Types::FLOAT ? 'f' : 'i';
        code += instruction("{}_{} r{}, r{}, r{}", op, suffix, dst, dst, rhs);
    }

    if (var) code += instruction("mov r{}, r{}", m_local_vars.at(var->name), dst);
    else {
        code += instruction("arr_set r{}, r{}, r{}", array, index, dst);
        code += instruction("load_i r{}, 0", array);
    }
    m_next_reg = saved;
    return code;
}

}
