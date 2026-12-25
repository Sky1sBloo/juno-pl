#include "doctest.h"
#include <string>
#include <variant>

import junopl.lexer;
import junopl.lexer.tokens;
import junopl.parser.handlers;
import junopl.parser.nodes.statements;

TEST_CASE("Parser Body - empty body") {
    std::string fileHandler;
    fileHandler = ("{ }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::TokenList tokens;
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        tokens.push_back(lexOutput.tokens.at(i));
    }

    auto result = JunoPL::parseBody(tokens);
    REQUIRE(result.has_value());
    CHECK(result.value().body.empty());
}

TEST_CASE("Parser Body - single var declaration") {
    std::string fileHandler;
    fileHandler = ("{ var x = 1; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::TokenList tokens;
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        tokens.push_back(lexOutput.tokens.at(i));
    }

    auto result = JunoPL::parseBody(tokens);
    REQUIRE(result.has_value());
    REQUIRE(result.value().body.size() == 1);
    CHECK(std::holds_alternative<JunoPL::VarDeclaration>(
        result.value().body.at(0)->statement));

    const auto &varDecl = std::get<JunoPL::VarDeclaration>(
        result.value().body.at(0)->statement);
    CHECK(varDecl.identifier == "x");
}

TEST_CASE("Parser Body - multiple statements") {
    std::string fileHandler;
    fileHandler = ("{ var x = 1; var y = 2; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::TokenList tokens;
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        tokens.push_back(lexOutput.tokens.at(i));
    }

    auto result = JunoPL::parseBody(tokens);
    REQUIRE(result.has_value());
    REQUIRE(result.value().body.size() == 2);
    CHECK(std::holds_alternative<JunoPL::VarDeclaration>(
        result.value().body.at(0)->statement));
    CHECK(std::holds_alternative<JunoPL::VarDeclaration>(
        result.value().body.at(1)->statement));
}

TEST_CASE("Parser Body - missing opening brace") {
    std::string fileHandler;
    fileHandler = ("var x = 1; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::TokenList tokens;
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        tokens.push_back(lexOutput.tokens.at(i));
    }

    auto result = JunoPL::parseBody(tokens);
    CHECK(!result.has_value());
}

TEST_CASE("Parser Body - missing closing brace") {
    std::string fileHandler;
    fileHandler = ("{ var x = 1;");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::TokenList tokens;
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        tokens.push_back(lexOutput.tokens.at(i));
    }

    auto result = JunoPL::parseBody(tokens);
    REQUIRE(result.has_value());
    REQUIRE(result.value().body.size() == 1);
    CHECK(std::holds_alternative<JunoPL::VarDeclaration>(
        result.value().body.at(0)->statement));
}

TEST_CASE("Parser Body - unexpected token") {
    std::string fileHandler;
    fileHandler = ("{ 123 }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::TokenList tokens;
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        tokens.push_back(lexOutput.tokens.at(i));
    }

    auto result = JunoPL::parseBody(tokens);
    REQUIRE(result.has_value());
    CHECK(result.value().body.empty());
}

TEST_CASE("Parser Body - list declaration") {
    std::string fileHandler;
    fileHandler = ("{ list items = [1, 2, 3]; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::TokenList tokens;
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        tokens.push_back(lexOutput.tokens.at(i));
    }

    auto result = JunoPL::parseBody(tokens);
    REQUIRE(result.has_value());
    REQUIRE(result.value().body.size() == 1);
    CHECK(std::holds_alternative<JunoPL::ListDeclaration>(
        result.value().body.at(0)->statement));

    const auto &listDecl = std::get<JunoPL::ListDeclaration>(
        result.value().body.at(0)->statement);
    CHECK(listDecl.identifier == "items");
    REQUIRE(listDecl.values.size() == 3);
}
