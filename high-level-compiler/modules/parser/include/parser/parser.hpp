#pragma once
#include <vector>
#include <expected>
#include <memory>
#include "core/logger.hpp"
#include "lexer/tokens.hpp"
#include "parser/ast.hpp"
#include "parser/errors.hpp"
#include "parser/arena_allocator.hpp"

namespace parser {

struct BindingPower {
    int left;
    int right;
};

class Parser {
public:
    Parser(ArenaAllocator& arena);
    Parser(ArenaAllocator& arena, std::shared_ptr<core::logger::ILogger> logger);
    std::expected<ast::Program, std::vector<ParserErr>> parse(std::vector<lexer::Token>&& tokens);
private:
    std::optional<ast::Type> parse_type(bool allow_void=false); // allow_void used for functions, dissallowed for variables
    ast::Expr* parse_array_alloc(ast::Types element_type);
    ast::Expr* default_initializer(ast::Types type, ast::Location loc);
    ast::Decl* parse_decl();
    ast::FuncDecl* parse_func_decl(bool is_external);
    ast::GlobalVarDecl* parse_global_var_decl(bool is_external);

    ast::Block* parse_block();
    ast::Stmt* parse_statement();
    ast::LocalVarDecl* parse_local_var_decl();
    ast::Stmt* parse_if_statement();
    ast::Stmt* parse_while_statement();
    ast::Stmt* parse_return_statement();
    ast::Stmt* parse_expression_statement();

    ast::Expr* parse_expression(int min_bp);
    ast::Expr* parse_prefix();
    void synchronize();
    void synchronize_statement();

    lexer::Token peek(unsigned int offset=0) const noexcept;
    lexer::Token consume() noexcept;
    void add_error(ParserErr err);
    std::optional<BindingPower> infix_binding_power(lexer::TokenType type);
    std::vector<lexer::Token> m_tokens;
    uint64_t m_curr=0;

    ArenaAllocator& m_arena;
    std::vector<ParserErr> m_errors;
    std::shared_ptr<core::logger::ILogger> m_logger;
};

} //namespace parser
