#include "parser/errors.hpp"
#include <format>

namespace parser {

ParserErr err_unexpected_token(const std::string& wanted, lexer::Token got) {
    auto message = std::format("Unexpected token at {}:{}. Wanted {}, got {}", got.source.line, got.source.column, wanted, got.value);
    return ParserErr{.message=message,.location=got.source,.wanted_token=wanted,.got_token=got.value};
}

ParserErr err_invalid_float(lexer::Token got) {
    auto message = std::format("Invalid float value {} at {}:{}", got.value, got.source.line, got.source.column);
    return ParserErr{.message=message,.location=got.source,.wanted_token="Float",.got_token=got.value};
}

ParserErr err_invalid_int(lexer::Token got) {
    auto message = std::format("Invalid integer value {} at {}:{}", got.value, got.source.line, got.source.column);
    return ParserErr{.message=message,.location=got.source,.wanted_token="Integer",.got_token=got.value};
}

}
