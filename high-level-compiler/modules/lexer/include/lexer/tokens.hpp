#pragma once
#include <string>
#include <stdint.h>

namespace lexer {

struct SourceLocation {
    uint64_t offset=0; // in bytes from beggining of the file
    uint64_t line=1; // only used for error messages
    uint64_t column=1; // only used for error messages
};

enum class TokenType {
    UNDEFINED,
    EndOfFile,

    IDENTIFIER,
    INT_LITERAL,
    FLOAT_LITERAL,

    STRING_LITERAL, 

    KEYWORD_TRUE,
    KEYWORD_FALSE,

    KEYWORD_INT,
    KEYWORD_FLOAT,
    KEYWORD_STRING,
    KEYWORD_BOOL,
    KEYWORD_FN,
    KEYWORD_VOID,
    KEYWORD_RETURN,

    KEYWORD_WHILE,
    KEYWORD_BREAK,
    KEYWORD_CONTINUE, 
    KEYWORD_IF,
    KEYWORD_ELSE,
    KEYWORD_ELIF,

    KEYWORD_EXTERN,

    OPERATOR_ADD,
    OPERATOR_SUB,
    OPERATOR_DIV,
    OPERATOR_MUL, 
    OPERATOR_ASSIGN, // = 

    OPERATOR_NOT,

    OPERATOR_ADD_ASSIGN, // +=
    OPERATOR_SUB_ASSIGN, // -=
    OPERATOR_DIV_ASSIGN, // /=
    OPERATOR_MUL_ASSIGN, // *=
    
    OPERATOR_EQUAL, // == 
    OPERATOR_NOT_EQUAL, // != 
    OPERATOR_MORE, // <
    OPERATOR_LESS, // >
    OPERATOR_MORE_OR_EQUAL, // <=
    OPERATOR_LESS_OR_EQUAL, // >=

    OPERATOR_AND, // &&
    OPERATOR_OR, // ||

    LPAREN, RPAREN, // ( )
    LBRACE, RBRACE, // { }
    LBRACKET, RBRACKET, // [ ]
    SEMICOLON, // ;
    COMMA // ,
};

struct Token {
    TokenType type;
    std::string value;
    SourceLocation source; // only used for error messages
};

} // namespace lexer
