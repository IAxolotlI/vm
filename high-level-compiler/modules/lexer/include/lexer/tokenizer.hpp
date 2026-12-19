#pragma once
#include <string>
#include <expected>
#include <vector>
#include <optional>
#include <unordered_map>
#include "core/logger.hpp"
#include "lexer/tokens.hpp"

namespace lexer {

enum class TokenizerEC {
    UNDEFINED_TOKEN,
    INTERNAL_ERROR,
    INVALID_ESCAPE,
    UNCLOSED_QUOTATION,
};

class Tokenizer {
public:
    Tokenizer();
    Tokenizer(std::shared_ptr<core::logger::ILogger> logger);
    std::expected<std::vector<Token>, TokenizerEC> tokenize(std::string text) noexcept;
private:
    void next(unsigned int shift=1) noexcept;
    std::optional<char> peek(unsigned int offset=0) const noexcept;
    std::optional<Token> parse_token_char() noexcept;

    std::expected<Token, TokenizerEC> parse_string_literal() noexcept;

    bool is_space(char c) const noexcept;
    bool valid_id_symbol(char c) const noexcept;

    SourceLocation get_source() const noexcept;

    uint64_t m_curr=0;
    uint64_t m_line=1;
    uint64_t m_col=1;

    std::string m_text;
    std::shared_ptr<core::logger::ILogger> m_logger;

    inline static const std::unordered_map<std::string_view, TokenType> m_token_chars = {
        {";", TokenType::SEMICOLON},

        {"+", TokenType::OPERATOR_ADD},
        {"-", TokenType::OPERATOR_SUB},
        {"*", TokenType::OPERATOR_MUL},
        {"/", TokenType::OPERATOR_DIV},
        {"=", TokenType::OPERATOR_ASSIGN},
        {"!", TokenType::OPERATOR_NOT},

        {"+=", TokenType::OPERATOR_ADD_ASSIGN},
        {"-=", TokenType::OPERATOR_SUB_ASSIGN},
        {"/=", TokenType::OPERATOR_DIV_ASSIGN},
        {"*=", TokenType::OPERATOR_MUL_ASSIGN},

        {"==", TokenType::OPERATOR_EQUAL},
        {"!=", TokenType::OPERATOR_NOT_EQUAL},
        {"<", TokenType::OPERATOR_MORE},
        {">", TokenType::OPERATOR_LESS},
        {"<=", TokenType::OPERATOR_MORE_OR_EQUAL},
        {">=", TokenType::OPERATOR_LESS_OR_EQUAL},

        {"&&", TokenType::OPERATOR_AND},
        {"||", TokenType::OPERATOR_OR},

        {"(", TokenType::LPAREN},
        {")", TokenType::RPAREN},
        {"{", TokenType::LBRACE},
        {"}", TokenType::RBRACE},
        {"[", TokenType::LBRACKET},
        {"]", TokenType::RBRACKET},
        {",", TokenType::COMMA}
    };

    inline static const std::unordered_map<std::string_view, TokenType> m_keywords = {
        {"string", TokenType::KEYWORD_STRING},
        {"break", TokenType::KEYWORD_BREAK},
        {"continue", TokenType::KEYWORD_CONTINUE},
        {"int", TokenType::KEYWORD_INT},
        {"float", TokenType::KEYWORD_FLOAT},
        {"bool", TokenType::KEYWORD_BOOL},
        {"true", TokenType::KEYWORD_TRUE},
        {"false", TokenType::KEYWORD_FALSE},
        {"void", TokenType::KEYWORD_VOID},
        {"return", TokenType::KEYWORD_RETURN},
        {"fn", TokenType::KEYWORD_FN},
        {"extern", TokenType::KEYWORD_EXTERN},
        {"while", TokenType::KEYWORD_WHILE},
        {"if", TokenType::KEYWORD_IF},
        {"else", TokenType::KEYWORD_ELSE},
        {"elif", TokenType::KEYWORD_ELIF},
    };

};

} // namespace lexer
