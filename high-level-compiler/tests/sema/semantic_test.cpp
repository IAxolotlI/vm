//AI
#include <sstream>
#include <catch2/catch_test_macros.hpp>
#include "lexer/tokenizer.hpp"
#include "parser/parser.hpp"
#include "sema/semantic.hpp"

using namespace sema;
using namespace parser::ast;

static std::optional<std::vector<SemaErr>> analyze_source(std::string code) {
    lexer::Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(std::move(code));
    REQUIRE(tokens);
    parser::ArenaAllocator arena{1000};
    parser::Parser p{arena};
    auto prog = p.parse(std::move(*tokens));
    REQUIRE(prog);
    SemanticAnalyzer analyzer;
    return analyzer.analyze(&*prog);
}

TEST_CASE("Parameters and locals obey the same scope rules", "[sema]") {
    REQUIRE_FALSE(analyze_source(R"(
        fn void f(int a) {
            { int b; }
            { int b; }
            if (true) int b; else int b;
            while (false) int b;
            int b;
        }
        fn void g(int a) { int b; }
    )"));
    for (auto code : {"fn void f(int x, int x) {}",
                      "fn void f(int x) { int x; }",
                      "fn void f() { int x; { int x; } }",
                      "fn void f() { int x; } int x;",
                      "extern fn void f(int x, int x);"}) {
        CAPTURE(code);
        auto errors = analyze_source(code);
        REQUIRE(errors);
        REQUIRE(errors->size() == 1);
        REQUIRE(errors->front().message.contains("Duplicate declaration"));
    }
}

TEST_CASE("Loop context ends with the loop", "[sema]") {
    auto errors = analyze_source(R"(
        fn void f() {
            while (true) {
                while (true) { break; }
                if (true) continue;
                break;
            }
            break;
            continue;
        }
    )");
    REQUIRE(errors);
    REQUIRE(errors->size() == 2);
    REQUIRE(errors->at(0).location.line == 8);
    REQUIRE(errors->at(1).location.line == 9);
}

TEST_CASE("Return statements and reachable function exits", "[sema]") {
    REQUIRE_FALSE(analyze_source(R"(
        fn int f(bool x, bool y) {
            if (x) return 1;
            elif (y) { return 2; }
            else return 3;
        }
        fn void g() { return; }
        fn int h() { while (true) { while (true) break; continue; break; } }
        fn int k() { while (true) { if (false) break; return 1; } }
    )"));
    for (auto code : {"fn int f() {}",
                      "fn int f(bool x) { if (x) return 1; }",
                      "fn int f(bool x) { while (x) return 1; }",
                      "fn int f(bool x) { while (true) { if (x) break; return 1; } }"}) {
        CAPTURE(code);
        auto errors = analyze_source(code);
        REQUIRE(errors);
        REQUIRE(errors->size() == 1);
        REQUIRE(errors->front().message.contains("without returning"));
    }
    auto errors = analyze_source("fn void f() { return 1; } fn int g() { return; }");
    REQUIRE(errors);
    REQUIRE(errors->size() == 2);
    REQUIRE(errors->at(0).message.contains("Void function"));
    REQUIRE(errors->at(1).message.contains("Non-void function"));
}

TEST_CASE("External declarations and local definitions", "[sema]") {
    REQUIRE_FALSE(analyze_source(R"(
        extern int[] values;
        extern fn int get(int index);
        fn int f(int a);
        fn int f(int x) { return get(x); }
    )"));
    for (auto code : {"extern int x = 1;", "extern fn void f() {}",
                      "extern fn void f(); fn void f() {}", "fn int f();"}) {
        CAPTURE(code);
        REQUIRE(analyze_source(code));
    }

    auto errors = analyze_source("fn int f();\nfn float f() { return 1.0; }");
    REQUIRE(errors);
    REQUIRE(errors->size() == 1);
    REQUIRE(errors->front().location.line == 2);
    REQUIRE(errors->front().message.contains("Return type"));
}

TEST_CASE("Statements check types already present on expressions", "[sema]") {
    Location loc{1, 1};
    IntLit value(loc, 1);
    value.type = Types::INT;
    GlobalVarDecl global(loc, "a", Types::BOOL, &value);
    LocalVarDecl local(loc);
    local.name = "b";
    local.type = Types::FLOAT;
    local.val = &value;
    ReturnStmt ret(loc);
    ret.val = &value;
    IfStmt branch(loc);
    branch.condition = &value;
    branch.then_branch = &ret;
    branch.else_branch = &ret;
    Block body(loc);
    body.content = {&local, &branch};
    FuncDecl func(loc);
    func.name = "f";
    func.content = &body;
    func.return_type = {Types::INT, true};
    Program prog{{&global, &func}};
    SemanticAnalyzer analyzer;
    auto errors = analyzer.analyze(&prog);
    REQUIRE(errors);
    REQUIRE(errors->size() == 5);
    REQUIRE(errors->at(0).message == "Global initializer type mismatch");
    REQUIRE(errors->at(1).message == "Local initializer type mismatch");
    REQUIRE(errors->at(2).message == "If condition type mismatch");
    REQUIRE(errors->at(3).message == "Return value type mismatch");
    REQUIRE(errors->at(4).message == "Return value type mismatch");
}

//AI
TEST_CASE("Resolve expression types throughout a function body", "[sema]") {
    lexer::Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(R"(
        fn int f(int[] a, int i) {
            a[i] += -get(i);
            if (i < len(a) && !false) print("ok");
            return a[i];
        }
        fn int get(int x) { return x * 2; }
    )");
    REQUIRE(tokens);
    parser::ArenaAllocator arena{1000};
    parser::Parser p{arena};
    auto prog = p.parse(std::move(*tokens));
    REQUIRE(prog);
    SemanticAnalyzer analyzer;
    REQUIRE_FALSE(analyzer.analyze(&*prog));

    std::ostringstream out;
    printProgram(*prog, out);
    REQUIRE_FALSE(out.str().contains("UNRESOLVED"));
    REQUIRE(out.str().contains("AssignExpr op=ADD_ASSIGN type=INT"));
    REQUIRE(out.str().contains("BinExpr op=AND type=BOOL"));
    REQUIRE(out.str().contains("ExprFuncCall name=\"print\" type=VOID"));
    REQUIRE(out.str().contains("VarRef name=\"a\" type=INT[]"));
}

TEST_CASE("Expressions use strict scalar and array types", "[sema]") {
    REQUIRE_FALSE(analyze_source(R"(
        int[] a = int[2];
        float b = -1.5 / 2.0;
        fn int[] copy(int[] x) { return x; }
        fn bool f(string name) {
            int[] data = copy(a);
            a = data;
            a[0] = a[1] = 1;
            return (name == "test" || b >= 0.0) && a[0] != 2;
        }
    )"));
    for (auto stmt : {"int x = x;", "bool x = 1;", "int x = 1 + 2.0;",
                      "true && 1;", "1 || 2;", "!3;", "-false;", "true < false;",
                      "int[] a = int[2]; a == a;", "string s = \"a\"; s += s;",
                      "int x = 1; x = false;", "int[] a = float[2];",
                      "int[] a = int[3]; a[true] = 1;", "int x = 1; x[0];",
                      "int[] a = int[1]; a[0] = false;", "if (1) return;",
                      "while (0.0) break;", "print(1) == print(2);",
                      "int x = print(1);", "print(int[5]);", "len(1);",
                      "len();", "print(1, 2);", "unknown();", "missing + 1;"}) {
        CAPTURE(stmt);
        auto errors = analyze_source(std::string("fn void f() { ") + stmt + " }");
        REQUIRE(errors);
        REQUIRE(errors->size() == 1);
    }
}

TEST_CASE("Check calls, names and use of void", "[sema]") {
    REQUIRE_FALSE(analyze_source(R"(
        extern fn float print(float x);
        float y = print(1.0);
        fn int f(int n) { if (n == 0) return 0; return f(n - 1); }
        fn int g() { int f = 3; return f(f); }
    )"));
    auto errors = analyze_source(R"(
        extern fn void foo(int[] a);
        fn int f() {
            foo(1);
            foo();
            { int x = 0; }
            x = 1;
            return foo(int[2]);
        }
    )");
    REQUIRE(errors);
    REQUIRE(errors->size() == 4);
    REQUIRE(errors->at(0).message.contains("Argument 1"));
    REQUIRE(errors->at(1).message.contains("expects 1"));
    REQUIRE(errors->at(2).message.contains("Undefined variable 'x'"));
    REQUIRE(errors->at(3).message.contains("Return value"));
}

TEST_CASE("VM literal limits", "[sema]") {
    REQUIRE_FALSE(analyze_source("int min = -140737488355328; int max = 140737488355327;"));
    auto errors = analyze_source("int a = -140737488355329; int b = 140737488355328; int[] c = int[536870912];");
    REQUIRE(errors);
    REQUIRE(errors->size() == 3);
}
