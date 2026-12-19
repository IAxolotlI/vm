#pragma once
#include "parser/ast.hpp"
#include <optional>
#include <unordered_map>
#include <vector>

namespace sema {

struct VariableSymbol {
    std::string name;
    parser::ast::Type type;
    parser::ast::Location decl_loc;
};

struct FunctionSymbol {
    explicit FunctionSymbol(const parser::ast::FuncDecl& decl);

    std::string name;
    parser::ast::Type ret_type;
    std::vector<parser::ast::FuncArgs> args;
    parser::ast::Location decl_loc;
    std::optional<parser::ast::Location> definition;
};

enum class SymbolTableEC {
    AlreadyDefined,
    ArgumentsMissmatch,
    ReturnTypeMissmatch,
    Ok,
};

class SymbolTable {
public:
    SymbolTable();
    void clear();
    bool ascend_level();
    void descend_level();
    const VariableSymbol* get_variable(const std::string& name) const;
    const FunctionSymbol* get_function(const std::string& name) const;
    const std::unordered_map<std::string, FunctionSymbol>& get_functions() const;
    SymbolTableEC add_function(FunctionSymbol func);
    SymbolTableEC add_variable(VariableSymbol var);
private:
    std::vector<std::unordered_map<std::string, VariableSymbol>> m_scope_layers;
    std::unordered_map<std::string, FunctionSymbol> m_functions;
};

} // namespace sema
