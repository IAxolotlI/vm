#include <catch2/catch_test_macros.hpp>
#include "codegen/code_gen.hpp"
#include "lexer/tokenizer.hpp"
#include "parser/parser.hpp"
#include "sema/semantic.hpp"

static std::string compile_source(std::string source) {
    lexer::Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(std::move(source));
    REQUIRE(tokens);
    parser::ArenaAllocator arena{1000};
    parser::Parser parser{arena};
    auto prog = parser.parse(std::move(*tokens));
    REQUIRE(prog);
    sema::SemanticAnalyzer analyzer;
    REQUIRE_FALSE(analyzer.analyze(&*prog));
    auto code = codegen::generate(*prog);
    REQUIRE(code);
    return *code;
}

TEST_CASE("Block exit releases the local array without clearing its alias", "[codegen]") {
    auto code = compile_source(R"(
        fn int[] keep(int[] a) {
            { int[] b = a; b[0] = 5; }
            return a;
        }
    )");
    INFO(code);
    REQUIRE(code.contains("mov r9, r1\n    load_i r1, 0"));
    REQUIRE(code.contains("arr_set r11, r12, r0\n    load_i r11, 0\n    load_i r10, 0\n    mov r0, r9"));
    REQUIRE_FALSE(code.contains("load_i r9, 0"));
    REQUIRE(code.contains("mov r0, r9\n    jmp _return_keep"));
}

TEST_CASE("Loop jumps clear only the arrays leaving scope", "[codegen]") {
    auto code = compile_source(R"(
        fn void f() {
            int[] a = int[1];
            while (true) {
                int[] b = a;
                while (true) {
                    int[] c = b;
                    if (true) continue;
                    break;
                }
                break;
            }
        }
    )");
    INFO(code);
    REQUIRE(code.contains("load_i r11, 0\n    jmp _while_"));
    REQUIRE(code.contains("load_i r11, 0\n    jmp _endwhile_"));
    REQUIRE(code.contains("load_i r10, 0\n    jmp _endwhile_"));
    REQUIRE_FALSE(code.contains("load_i r9, 0"));
}

TEST_CASE("Array calls drop temporary arguments and discarded results", "[codegen]") {
    auto code = compile_source(R"(
        extern fn int[] identity(int[] a);
        fn void f() {
            int[] a = int[2];
            identity(a);
            a = int[3];
        }
    )");
    INFO(code);
    REQUIRE(code.contains("mov r1, r10\n    load_i r10, 0\n    call identity"));
    REQUIRE(code.contains("call identity\n    load_i r1, 0\n    load_i r0, 0"));
    REQUIRE(code.contains("load_i r9, 0\n    new_array r0, 3"));
    REQUIRE(code.contains("mov r9, r0\n    load_i r0, 0"));
}
