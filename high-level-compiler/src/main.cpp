#include "lexer/tokenizer.hpp"
#include "core/sync_logger.hpp"
#include "parser/parser.hpp"
#include "parser/ast.hpp"
#include "sema/semantic.hpp"
#include "codegen/code_gen.hpp"
#include <fstream>
#include <sstream>
#include <filesystem>
#include <utility>
#include <print>

int main(int argc, char** argv) {
    if (argc != 2 && !(argc == 4 && std::string_view(argv[2]) == "-o")) {
        std::println("Usage {} input [-o output.gasm]", argv[0]);
        return 1;
    }
    std::string contents{};
    {
        std::ifstream input(argv[1]);
        std::stringstream contents_stream;
        if (!input.is_open()) {
            std::println(stderr, "Cannot open {}", argv[1]);
            return 1;
        }
        contents_stream << input.rdbuf();
        contents = contents_stream.str();
        input.close();
    }
    using namespace core::logger;
    std::shared_ptr<ILogger> logger = std::make_shared<LoggerSync>(LogLevel::WARNING, std::cerr);

    auto tokenizer = lexer::Tokenizer(logger);
    auto res = tokenizer.tokenize(std::move(contents));

    if (!res) {
        LOG_ERROR("Lexer failed");
        return 1;
    }

    parser::ArenaAllocator arena{1000};
    auto parser = parser::Parser(arena, logger);
    auto parser_res = parser.parse(std::move(*res));

    if (!parser_res) {
        LOG_ERROR("Parser failed");
        for (auto err : parser_res.error()) {
            LOG_ERROR("Parser error: {}", err.message);
        }
        return 1;
    }

    sema::SemanticAnalyzer analyzer;
    if (auto errors = analyzer.analyze(&*parser_res)) {
        for (const auto& err : *errors) {
            std::println(stderr, "{}:{}:{}: {}", argv[1], err.location.line, err.location.col, err.message);
        }
        return 1;
    }

    if (argc == 2) {
        parser::ast::printProgram(*parser_res, std::cout);
        return 0;
    }
    auto assembly = codegen::generate(*parser_res);
    if (!assembly) {
        const auto& err = assembly.error();
        std::println(stderr, "{}:{}:{}: {}", argv[1], err.loc.line, err.loc.col, err.message);
        return 1;
    }
    std::error_code ec;
    if (std::filesystem::equivalent(argv[1], argv[3], ec)) {
        std::println(stderr, "Input and output must be different files");
        return 1;
    }
    std::ofstream out(argv[3]);
    out << *assembly;
    out.close();
    if (!out) {
        std::println(stderr, "Cannot write {}", argv[3]);
        return 1;
    }

    return 0;
}
