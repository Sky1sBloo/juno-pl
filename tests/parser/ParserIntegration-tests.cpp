#include "doctest.h"
#include <string>
#include <variant>

import junopl.lexer;
import junopl.lexer.tokens;
import junopl.parser;
import junopl.parser.nodes;
import junopl.parser.nodes.expressions;
import junopl.parser.nodes.statements;

TEST_CASE("Parser links documentation comments to declarations") {
    std::string source =
        "program test;\n"
        "/// Adds values.\n"
        "/// Second line.\n"
        "instr add(a, b) { }\n"
        "/** Block doc */\n"
        "var value = 1;\n"
        "expr twice(x) x + x;\n"
        "on start() {\n"
        "    /// Local docs.\n"
        "    var local = 2;\n"
        "}\n";

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 4);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 4);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 4);

    const auto &add =
        std::get<JunoPL::FunctionNode>(parseOutput.root->body.at(0));
    CHECK(add.docs == "Adds values.\nSecond line.");

    const auto &value =
        std::get<JunoPL::VarDeclaration>(parseOutput.root->body.at(1));
    CHECK(value.docs == "Block doc");

    const auto &twice =
        std::get<JunoPL::CustomExpression>(parseOutput.root->body.at(2));
    CHECK(twice.docs.empty());

    const auto &start =
        std::get<JunoPL::EventNode>(parseOutput.root->body.at(3));
    REQUIRE(start.body.body.size() == 1);
    const auto &local = std::get<JunoPL::VarDeclaration>(
        start.body.body.at(0)->statement);
    CHECK(local.docs == "Local docs.");
}

TEST_CASE("Parser does not attach detached or trailing docs") {
    std::string source =
        "program test;\n"
        "/// Detached.\n"
        "\n"
        "var a = 1; /// trailing\n"
        "instr foo() { }\n"
        "/** inline */ var b = 2;\n"
        "instr bar() { }\n"
        "/// shared\n"
        "var c = 3; var d = 4;\n";

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 6);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 6);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 6);

    CHECK(std::get<JunoPL::VarDeclaration>(parseOutput.root->body.at(0))
              .docs.empty());
    CHECK(std::get<JunoPL::FunctionNode>(parseOutput.root->body.at(1))
              .docs.empty());
    CHECK(std::get<JunoPL::VarDeclaration>(parseOutput.root->body.at(2))
              .docs.empty());
    CHECK(std::get<JunoPL::FunctionNode>(parseOutput.root->body.at(3))
              .docs.empty());
    CHECK(std::get<JunoPL::VarDeclaration>(parseOutput.root->body.at(4))
              .docs == "shared");
    CHECK(std::get<JunoPL::VarDeclaration>(parseOutput.root->body.at(5))
              .docs.empty());
}

TEST_CASE("Parser List Declaration Test") {
    std::string fileHandler;
    fileHandler = ("program test; list identifier = [1, \"a\", false];");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);

    CHECK(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);
    REQUIRE(std::holds_alternative<JunoPL::ListDeclaration>(
        parseOutput.root->body.at(0)));

    const auto &listDecl =
        std::get<JunoPL::ListDeclaration>(parseOutput.root->body.at(0));
    CHECK(listDecl.identifier == "identifier");
    REQUIRE(listDecl.values.size() == 3);
    CHECK(std::get<JunoPL::Value>(listDecl.values.at(0)->value).value == "1");
    CHECK(std::get<JunoPL::Value>(listDecl.values.at(1)->value).value == "a");
    CHECK(std::get<JunoPL::Value>(listDecl.values.at(2)->value).value ==
          "false");
}

TEST_CASE("Parser Expression Operators Test") {
    std::string fileHandler;
    fileHandler = ("program test; expr choose(a, b, c) not a ? b + 1 else c * 2;");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);

    CHECK(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);
    REQUIRE(std::holds_alternative<JunoPL::CustomExpression>(
        parseOutput.root->body.at(0)));

    const auto &exprNode =
        std::get<JunoPL::CustomExpression>(parseOutput.root->body.at(0));
    CHECK(exprNode.identifier == "choose");
    REQUIRE(exprNode.expression);

    const auto &ternary = std::get<JunoPL::TernaryOp>(exprNode.expression->value);
    const auto &condition = std::get<JunoPL::UnaryOp>(ternary.condition->value);
    CHECK(condition.operation == JunoPL::UnaryOp::Operation::NOT);

    const auto &trueBranch = std::get<JunoPL::BinaryOp>(ternary.valueIfTrue->value);
    CHECK(trueBranch.operation == JunoPL::BinaryOp::Operation::ADD);

    const auto &falseBranch =
        std::get<JunoPL::BinaryOp>(ternary.valueIfFalse->value);
    CHECK(falseBranch.operation == JunoPL::BinaryOp::Operation::MULTIPLY);
}
