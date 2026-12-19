#include "sema/errors.hpp"
#include <format>

namespace sema {

using parser::ast::Location;

SemaErr err_duplicate_decl(parser::ast::Location old_loc, parser::ast::Location new_loc, std::string name) {
    return {std::format("Duplicate declaration of '{}'. Previous declaration at {}:{}",
            name, old_loc.line, old_loc.col), new_loc};
}

SemaErr err_decl_defn_mismatch(Location decl, Location defn, const std::string& name, SymbolTableEC ec) {
    auto info = ec == SymbolTableEC::ArgumentsMissmatch ? "Arguments" : "Return type";
    return {std::format("{} of '{}' differs from declaration at {}:{}", info, name, decl.line, decl.col), defn};
}

SemaErr err_missing_definition(Location loc, const std::string& name) {
    return {std::format("Missing definition of '{}'", name), loc};
}

SemaErr err_extern_definition(Location loc, const std::string& name) {
    return {std::format("External function '{}' is defined locally", name), loc};
}

SemaErr err_missing_return(Location loc, const std::string& name) {
    return {std::format("Function '{}' can end without returning a value", name), loc};
}

SemaErr err_extern_initializer(Location loc) {
    return {"External variable cannot have an initializer", loc};
}

SemaErr err_extern_body(Location loc) {
    return {"External function cannot have a body", loc};
}

SemaErr err_break_outside_loop(Location loc) {
    return {"'break' outside a loop", loc};
}

SemaErr err_continue_outside_loop(Location loc) {
    return {"'continue' outside a loop", loc};
}

SemaErr err_unexpected_return(Location loc) {
    return {"Void function cannot return a value", loc};
}

SemaErr err_missing_return_value(Location loc) {
    return {"Non-void function must return a value", loc};
}

SemaErr err_global_initializer_type(Location loc) {
    return {"Global initializer type mismatch", loc};
}

SemaErr err_local_initializer_type(Location loc) {
    return {"Local initializer type mismatch", loc};
}

SemaErr err_if_condition_type(Location loc) {
    return {"If condition type mismatch", loc};
}

SemaErr err_while_condition_type(Location loc) {
    return {"While condition type mismatch", loc};
}

SemaErr err_return_type(Location loc) {
    return {"Return value type mismatch", loc};
}

std::logic_error err_unexpected_declaration(Location loc) {
    return std::logic_error(std::format("Unexpected declaration in global scope at {}:{}", loc.line, loc.col));
}

std::logic_error err_unexpected_statement(Location loc) {
    return std::logic_error(std::format("Unexpected statement at {}:{}", loc.line, loc.col));
}


//AI
static std::string type_name(parser::ast::Type type) {
    using parser::ast::Types;
    std::string name;
    switch (type.base) {
        case Types::INT: name = "int"; break;
        case Types::FLOAT: name = "float"; break;
        case Types::BOOL: name = "bool"; break;
        case Types::STRING: name = "string"; break;
        case Types::VOID: name = "void"; break;
        case Types::UNRESOLVED: name = "unresolved"; break;
    }
    if (type.is_array) name += "[]";
    return name;
}

SemaErr err_undefined_func(Location loc, const std::string& name) {
    return {std::format("Undefined function '{}'", name), loc};
}

SemaErr err_undefined_var(Location loc, const std::string& name) {
    return {std::format("Undefined variable '{}'", name), loc};
}

SemaErr err_int_range(Location loc) {
    return {"Integer literal exceeds the signed 48-bit range", loc};
}

SemaErr err_array_size(Location loc) {
    return {"Array size is outside the VM's supported range", loc};
}

SemaErr err_binary_operands(Location loc, parser::ast::Type lhs, parser::ast::Type rhs) {
    return {std::format("Invalid operands '{}' and '{}' for binary operator", type_name(lhs), type_name(rhs)), loc};
}

SemaErr err_unary_operand(Location loc, parser::ast::Op op, parser::ast::Type type) {
    auto symbol = op == parser::ast::Op::NEG ? "-" : "!";
    return {std::format("Invalid operand '{}' for unary '{}'", type_name(type), symbol), loc};
}

SemaErr err_assignment_target(Location loc) {
    return {"Assignment requires a variable or array element", loc};
}

SemaErr err_assignment_type(Location loc, parser::ast::Type lhs, parser::ast::Type rhs) {
    return {std::format("Cannot assign '{}' to '{}'", type_name(rhs), type_name(lhs)), loc};
}

SemaErr err_compound_assignment(Location loc) {
    return {"Compound assignment requires numeric operands", loc};
}

SemaErr err_not_array(Location loc) {
    return {"Cannot index a non-array value", loc};
}

SemaErr err_index_type(Location loc) {
    return {"Array index must be an int", loc};
}

SemaErr err_arg_count(Location loc, const std::string& name, size_t expected, size_t got) {
    return {std::format("'{}' expects {} argument(s), got {}", name, expected, got), loc};
}

SemaErr err_arg_type(Location loc, const std::string& name, size_t index, parser::ast::Type expected, parser::ast::Type got) {
    return {std::format("Argument {} of '{}' expects '{}', got '{}'", index, name, type_name(expected), type_name(got)), loc};
}

SemaErr err_len_argument(Location loc) {
    return {"len expects an array", loc};
}

SemaErr err_print_argument(Location loc) {
    return {"print expects an int, float, bool or string", loc};
}

std::logic_error err_unexpected_expression(Location loc) {
    return std::logic_error(std::format("Unexpected expression at {}:{}", loc.line, loc.col));
}

} // namespace sema
