#include <catch2/catch_test_macros.hpp>
#include "sema/symbol_table.hpp"
#include "sema/semantic.hpp"

using namespace sema;
using namespace parser::ast;

TEST_CASE("Variable shadowing IS AN ERROR", "[sema]") {
    SymbolTable table;
    REQUIRE_FALSE(table.ascend_level());
    REQUIRE(table.add_variable({"x", Types::INT, {1, 1}}) == SymbolTableEC::Ok);
    REQUIRE(table.add_variable({"x", Types::BOOL, {2, 1}}) == SymbolTableEC::AlreadyDefined);

    table.descend_level();
    REQUIRE(table.add_variable({"x", Types::FLOAT, {3, 1}}) == SymbolTableEC::AlreadyDefined);
    REQUIRE(table.add_variable({"arg", Types::INT, {4, 1}}) == SymbolTableEC::Ok);
    table.descend_level();
    REQUIRE(table.add_variable({"arg", Types::INT, {5, 1}}) == SymbolTableEC::AlreadyDefined);
    auto var = table.get_variable("x");
    REQUIRE(var);
    REQUIRE(var->decl_loc.line == 1);
}

TEST_CASE("One level blocks share different namespaces", "[sema]") {
    SymbolTable table;
    table.descend_level();
    REQUIRE(table.add_variable({"x", Types::INT, {1, 1}}) == SymbolTableEC::Ok);
    REQUIRE(table.ascend_level());
    REQUIRE_FALSE(table.get_variable("x"));
    table.descend_level();
    REQUIRE(table.add_variable({"x", Types::FLOAT, {2, 1}}) == SymbolTableEC::Ok);
}

TEST_CASE("Functions and variables have separate namespaces", "[sema]") {
    SymbolTable table;
    FuncDecl decl({1, 1});
    decl.name = "x";
    decl.return_type = Types::INT;
    Block block({1, 12});
    decl.content = &block;

    REQUIRE(table.add_function(FunctionSymbol{decl}) == SymbolTableEC::Ok);
    REQUIRE(table.add_variable({"x", Types::BOOL, {2, 1}}) == SymbolTableEC::Ok);
    REQUIRE(table.get_function("x"));
    REQUIRE(table.get_function("x")->definition.value().col == decl.loc.col);
    REQUIRE(table.get_variable("x"));
    REQUIRE(table.get_variable("x")->type == Types::BOOL);

    table.descend_level();
    table.clear();
    REQUIRE_FALSE(table.ascend_level());
    REQUIRE_FALSE(table.get_variable("x"));
    REQUIRE_FALSE(table.get_function("x"));
    REQUIRE(table.get_functions().empty());
}

TEST_CASE("Function declaration followed by a definition", "[sema]") {
    SymbolTable table;
    FuncDecl decl({1, 1});
    decl.name = "f";
    decl.return_type = Types::INT;
    decl.args.push_back({{1, 10}, "a", Types::INT});
    REQUIRE(table.add_function(FunctionSymbol{decl}) == SymbolTableEC::Ok);

    FuncDecl def({2, 1});
    def.name = "f";
    def.return_type = Types::INT;
    def.args.push_back({{2, 10}, "x", Types::INT});
    Block block({2, 17});
    def.content = &block;

    auto func = table.get_function("f");
    REQUIRE(func);
    SECTION("Matching types with different parameter names") {
        REQUIRE(table.add_function(FunctionSymbol{def}) == SymbolTableEC::Ok);
        REQUIRE(func->decl_loc.line == 1);
        REQUIRE(func->definition.value().line == def.loc.line);
        REQUIRE(func->args.at(0).name == "x");
        REQUIRE(table.add_function(FunctionSymbol{def}) == SymbolTableEC::AlreadyDefined);
        REQUIRE(table.add_function(FunctionSymbol{decl}) == SymbolTableEC::AlreadyDefined);
    }
    SECTION("Repeated prototype") {
        REQUIRE(table.add_function(FunctionSymbol{decl}) == SymbolTableEC::AlreadyDefined);
        REQUIRE_FALSE(func->definition);
        REQUIRE(func->args.at(0).name == "a");
    }
    SECTION("Return type missmatch") {
        def.return_type = Types::FLOAT;
        REQUIRE(table.add_function(FunctionSymbol{def}) == SymbolTableEC::ReturnTypeMissmatch);
        REQUIRE_FALSE(func->definition);
        REQUIRE(func->args.at(0).name == "a");
    }
    SECTION("Argument count missmatch") {
        def.args.clear();
        REQUIRE(table.add_function(FunctionSymbol{def}) == SymbolTableEC::ArgumentsMissmatch);
        REQUIRE_FALSE(func->definition);
        REQUIRE(func->args.at(0).name == "a");
    }
    SECTION("Argument type missmatch") {
        def.args[0].type = Types::BOOL;
        REQUIRE(table.add_function(FunctionSymbol{def}) == SymbolTableEC::ArgumentsMissmatch);
        REQUIRE_FALSE(func->definition);
        REQUIRE(func->args.at(0).name == "a");
    }
    // error. function is dead, missmatch
}

TEST_CASE("Registration reports the previous definition and resets between programs", "[sema]") {
    FuncDecl decl({1, 1});
    decl.name = "f";
    //AI decl.return_type = Types::INT;
    decl.return_type = Types::VOID; //AI Empty body is valid for void.
    FuncDecl def = decl;
    def.loc = {2, 1};
    Block block({2, 12});
    def.content = &block;
    FuncDecl duplicate = def;
    duplicate.loc = {3, 1};

    SemanticAnalyzer analyzer;
    Program prog{{&decl, &def, &duplicate}};
    auto errors = analyzer.analyze(&prog);
    REQUIRE(errors);
    REQUIRE(errors->size() == 1);
    REQUIRE(errors->front().location.line == 3);
    REQUIRE(errors->front().message.contains("2:1"));

    prog.decls.pop_back();
    REQUIRE_FALSE(analyzer.analyze(&prog));
}
