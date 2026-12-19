#include <catch2/catch_test_macros.hpp>
#include <string>
#include <sstream>
#include "parser/parser.hpp"
#include "lexer/tokenizer.hpp"

TEST_CASE("Parse function", "[parser]") {
    using namespace parser;

    std::string text = "fn int main(int arg_1, int arg_2, int arg_3) {\nreturn 0;\n}";
    lexer::Tokenizer tokenizer{};
    auto tokenizer_res = tokenizer.tokenize(text);
    REQUIRE(tokenizer_res.has_value());
    REQUIRE(!tokenizer_res->empty());

    parser::ArenaAllocator arena{1000};
    Parser p{arena}; 
}

//AI
TEST_CASE("Print array assignment and loop statements", "[parser]") {
    using namespace parser::ast;
    Location loc{1, 1};
    ArrayAllocExpr alloc(loc, Types::STRING, 10);
    LocalVarDecl decl(loc);
    decl.name = "a";
    decl.type = {Types::STRING, true};
    decl.val = &alloc;
    REQUIRE(decl.type != Types::STRING);

    VarRef a(loc, "a");
    IntLit i(loc, 3);
    ArrayIndexExpr index(loc, &a, &i);
    StringLit value(loc, "abc");
    AssignExpr assign(loc, AssignOp::ASSIGN, &index, &value);
    ExprStmt stmt(loc);
    stmt.expr = &assign;
    BreakStmt stop(loc);
    ContinueStmt skip(loc);
    Block block(loc);
    block.content = {&decl, &stmt, &stop, &skip};
    FuncDecl func(loc);
    func.content = &block;
    std::ostringstream out;
    printProgram(Program{{&func}}, out);
    for (auto text : {"STRING[]", "ArrayAllocExpr", "ArrayIndexExpr", "StringLit", "BreakStmt", "ContinueStmt"}) {
        REQUIRE(out.str().contains(text));
    }
}

//AI
TEST_CASE("Parse arrays, strings and indexed assignments", "[parser]") {
    using namespace parser::ast;
    lexer::Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(R"(
        string[] names = string[3];
        fn int[] make(int[] a, string s) {
            int[] b = int[100];
            a[i + 1] += -b[2];
            names[0] = "hello";
            print(len(b));
            return b;
        }
    )");
    REQUIRE(tokens);
    parser::ArenaAllocator arena{1000};
    parser::Parser p{arena};
    auto prog = p.parse(std::move(*tokens));
    REQUIRE(prog);
    auto global = dynamic_cast<GlobalVarDecl*>(prog->decls.at(0));
    REQUIRE(global);
    REQUIRE(global->type == Type(Types::STRING, true));
    auto alloc = dynamic_cast<ArrayAllocExpr*>(global->val);
    REQUIRE(alloc);
    REQUIRE(alloc->size == 3);
    REQUIRE(alloc->element_type == Types::STRING);
    auto func = dynamic_cast<FuncDecl*>(prog->decls.at(1));
    REQUIRE(func);
    REQUIRE(func->return_type == Type(Types::INT, true));
    REQUIRE(func->args.at(0).type == func->return_type);
    REQUIRE(func->args.at(1).type == Types::STRING);
    REQUIRE(func->content);
    auto stmt = dynamic_cast<ExprStmt*>(func->content->content.at(1));
    REQUIRE(stmt);
    auto assign = dynamic_cast<AssignExpr*>(stmt->expr);
    REQUIRE(assign);
    REQUIRE(assign->op == AssignOp::ADD_ASSIGN);
    auto lhs = dynamic_cast<ArrayIndexExpr*>(assign->lhs);
    REQUIRE(lhs);
    auto index = dynamic_cast<BinExpr*>(lhs->index);
    REQUIRE(index);
    REQUIRE(index->op == Op::ADD);
    auto neg = dynamic_cast<UnaryExpr*>(assign->value);
    REQUIRE(neg);
    REQUIRE(dynamic_cast<ArrayIndexExpr*>(neg->lhs));
}

//AI
TEST_CASE("Logical precedence inside a loop", "[parser]") {
    using namespace parser::ast;
    lexer::Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(R"(
        fn void f() {
            while (a || b && c == d) {
                if (a) continue;
                break;
            }
        }
    )");
    REQUIRE(tokens);
    parser::ArenaAllocator arena{1000};
    parser::Parser p{arena};
    auto prog = p.parse(std::move(*tokens));
    REQUIRE(prog);
    auto func = dynamic_cast<FuncDecl*>(prog->decls.at(0));
    REQUIRE(func);
    REQUIRE(func->content);
    auto loop = dynamic_cast<WhileStmt*>(func->content->content.at(0));
    REQUIRE(loop);
    auto cond = dynamic_cast<BinExpr*>(loop->condition);
    REQUIRE(cond);
    REQUIRE(cond->op == Op::OR);
    auto rhs = dynamic_cast<BinExpr*>(cond->rhs);
    REQUIRE(rhs);
    REQUIRE(rhs->op == Op::AND);
    auto eq = dynamic_cast<BinExpr*>(rhs->rhs);
    REQUIRE(eq);
    REQUIRE(eq->op == Op::EQUAL);
    auto block = dynamic_cast<Block*>(loop->content);
    REQUIRE(block);
    auto branch = dynamic_cast<IfStmt*>(block->content.at(0));
    REQUIRE(branch);
    REQUIRE(dynamic_cast<ContinueStmt*>(branch->then_branch));
    REQUIRE(dynamic_cast<BreakStmt*>(block->content.at(1)));
}

//AI
TEST_CASE("Reject invalid array and statement syntax", "[parser]") {
    lexer::Tokenizer tokenizer;
    parser::ArenaAllocator arena{1000};
    parser::Parser p{arena};
    for (auto stmt : {"int[][] a = int[2];", "int[] a;", "int[] a = int[0];",
                      "int[] a = int[n];", "int[] a = int[999999999999999999999];",
                      "a[] = 1;", "a[i = 1;", "1 = a;", "break", "continue", "a || ;"}) {
        CAPTURE(stmt);
        auto tokens = tokenizer.tokenize(std::string("fn void f() { ") + stmt + " }");
        REQUIRE(tokens);
        REQUIRE_FALSE(p.parse(std::move(*tokens)));
    }
}

TEST_CASE("Extern parsing", "[parser]") {
    lexer::Tokenizer tokenizer;
    parser::ArenaAllocator arena{1000};
    parser::Parser p{arena};
    std::string code = "extern fn int sum(int n1, int n2);\n extern string lit;";
    auto tokens = tokenizer.tokenize(code);
    REQUIRE(tokens);
    REQUIRE(p.parse(std::move(*tokens)));
}

//AI
TEST_CASE("Default initializers for global and local scalars", "[parser]") {
    using namespace parser::ast;
    lexer::Tokenizer tokenizer;
    auto tokens = tokenizer.tokenize(R"(
        int a; float b; bool c; string d;
        extern string imported;
        fn void f() { int i; float j; bool k; string s; int n = 42; }
    )");
    REQUIRE(tokens);
    parser::ArenaAllocator arena{1000};
    parser::Parser p{arena};
    auto prog = p.parse(std::move(*tokens));
    REQUIRE(prog);

    auto imported = dynamic_cast<GlobalVarDecl*>(prog->decls.at(4));
    REQUIRE(imported);
    REQUIRE_FALSE(imported->val);
    auto func = dynamic_cast<FuncDecl*>(prog->decls.at(5));
    REQUIRE(func);
    REQUIRE(func->content);

    auto check_defaults = [](Expr* a, Expr* b, Expr* c, Expr* d) {
        REQUIRE(dynamic_cast<IntLit&>(*a).val == 0);
        REQUIRE(dynamic_cast<FloatLit&>(*b).val == 0.0);
        REQUIRE_FALSE(dynamic_cast<BoolLit&>(*c).val);
        REQUIRE(dynamic_cast<StringLit&>(*d).val.empty());
    };
    auto global = [&](size_t i) {
        auto var = dynamic_cast<GlobalVarDecl*>(prog->decls.at(i));
        REQUIRE(var);
        REQUIRE(var->val);
        return var->val;
    };
    auto local = [&](size_t i) {
        auto var = dynamic_cast<LocalVarDecl*>(func->content->content.at(i));
        REQUIRE(var);
        REQUIRE(var->val);
        return var->val;
    };
    check_defaults(global(0), global(1), global(2), global(3));
    check_defaults(local(0), local(1), local(2), local(3));
    REQUIRE(dynamic_cast<IntLit&>(*local(4)).val == 42);
}
