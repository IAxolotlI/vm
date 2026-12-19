#pragma once
#include <string>
#include <stdexcept>
#include "sema/symbol_table.hpp"
#include "parser/ast.hpp"

namespace sema {

struct SemaErr {
    std::string message;
    parser::ast::Location location;
};

SemaErr err_duplicate_decl(parser::ast::Location old_loc, parser::ast::Location new_loc, std::string name);
SemaErr err_decl_defn_mismatch(parser::ast::Location decl, parser::ast::Location defn, const std::string& name, SymbolTableEC ec);
SemaErr err_missing_definition(parser::ast::Location loc, const std::string& name);
SemaErr err_extern_definition(parser::ast::Location loc, const std::string& name);
SemaErr err_missing_return(parser::ast::Location loc, const std::string& name);
SemaErr err_extern_initializer(parser::ast::Location loc);
SemaErr err_extern_body(parser::ast::Location loc);
SemaErr err_break_outside_loop(parser::ast::Location loc);
SemaErr err_continue_outside_loop(parser::ast::Location loc);
SemaErr err_unexpected_return(parser::ast::Location loc);
SemaErr err_missing_return_value(parser::ast::Location loc);
SemaErr err_global_initializer_type(parser::ast::Location loc);
SemaErr err_local_initializer_type(parser::ast::Location loc);
SemaErr err_if_condition_type(parser::ast::Location loc);
SemaErr err_while_condition_type(parser::ast::Location loc);
SemaErr err_return_type(parser::ast::Location loc);
std::logic_error err_unexpected_declaration(parser::ast::Location loc);
std::logic_error err_unexpected_statement(parser::ast::Location loc);

//AI
SemaErr err_undefined_func(parser::ast::Location loc, const std::string& name);
SemaErr err_undefined_var(parser::ast::Location loc, const std::string& name);
SemaErr err_int_range(parser::ast::Location loc);
SemaErr err_array_size(parser::ast::Location loc);
SemaErr err_binary_operands(parser::ast::Location loc, parser::ast::Type lhs, parser::ast::Type rhs);
SemaErr err_unary_operand(parser::ast::Location loc, parser::ast::Op op, parser::ast::Type type);
SemaErr err_assignment_target(parser::ast::Location loc);
SemaErr err_assignment_type(parser::ast::Location loc, parser::ast::Type lhs, parser::ast::Type rhs);
SemaErr err_compound_assignment(parser::ast::Location loc);
SemaErr err_not_array(parser::ast::Location loc);
SemaErr err_index_type(parser::ast::Location loc);
SemaErr err_arg_count(parser::ast::Location loc, const std::string& name, size_t expected, size_t got);
SemaErr err_arg_type(parser::ast::Location loc, const std::string& name, size_t index, parser::ast::Type expected, parser::ast::Type got);
SemaErr err_len_argument(parser::ast::Location loc);
SemaErr err_print_argument(parser::ast::Location loc);
std::logic_error err_unexpected_expression(parser::ast::Location loc);

} // namespace sema
