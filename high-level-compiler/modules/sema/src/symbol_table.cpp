#include "sema/symbol_table.hpp"
#include <utility>

namespace sema {

FunctionSymbol::FunctionSymbol(const parser::ast::FuncDecl& decl)
    : name(decl.name)
    , ret_type(decl.return_type)
    , args(decl.args)
    , decl_loc(decl.loc)
{
    if (decl.content) definition = decl.loc;
}

SymbolTable::SymbolTable()
    : m_scope_layers(1)
{}

void SymbolTable::clear() {
    m_scope_layers.clear();
    m_scope_layers.emplace_back();
    m_functions.clear();
}

bool SymbolTable::ascend_level() {
    if (m_scope_layers.size() <= 1) return false;
    m_scope_layers.pop_back();
    return true;
}

void SymbolTable::descend_level() {
    m_scope_layers.emplace_back();
}

const VariableSymbol* SymbolTable::get_variable(const std::string& name) const {
    for (auto it=m_scope_layers.rbegin(); it!=m_scope_layers.rend(); ++it) {
        auto var = it->find(name);
        if (var != it->end()) return &var->second;
    }
    return nullptr;
}

const FunctionSymbol* SymbolTable::get_function(const std::string& name) const {
    auto func = m_functions.find(name);
    if (func == m_functions.end()) return nullptr;
    return &func->second;
}

SymbolTableEC SymbolTable::add_function(FunctionSymbol func) {
    auto found = m_functions.find(func.name);
    if (found == m_functions.end()) {
        m_functions.emplace(func.name, std::move(func));
        return SymbolTableEC::Ok;
    }

    auto& prev = found->second;
    if (prev.definition || !func.definition) return SymbolTableEC::AlreadyDefined;
    if (func.ret_type != prev.ret_type) return SymbolTableEC::ReturnTypeMissmatch;
    if (func.args.size() != prev.args.size()) return SymbolTableEC::ArgumentsMissmatch;
    for (size_t i=0; i<func.args.size(); ++i) {
        if (func.args[i].type != prev.args[i].type) return SymbolTableEC::ArgumentsMissmatch;
    }
    prev.args = std::move(func.args);
    prev.definition = func.definition;
    return SymbolTableEC::Ok;
}

SymbolTableEC SymbolTable::add_variable(VariableSymbol var) {
    if (get_variable(var.name)) return SymbolTableEC::AlreadyDefined;
    auto& top = m_scope_layers.back();
    top.emplace(var.name, std::move(var));
    return SymbolTableEC::Ok;
}

const std::unordered_map<std::string, FunctionSymbol>& SymbolTable::get_functions() const {
    return m_functions;
}

} // namespace sema
