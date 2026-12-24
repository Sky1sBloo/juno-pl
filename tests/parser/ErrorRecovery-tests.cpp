#include "doctest.h"
#include <string>
#include <variant>

import junopl.lexer;
import junopl.lexer.tokens;
import junopl.parser;
import junopl.parser.nodes;
import junopl.parser.nodes.statements;
import junopl.parser.nodes.expressions;
import junopl.tests.filehandler;

TEST_CASE("Error Recovery - multiple errors in body") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { var x = ; var y = 2; var z = ; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    // Should have errors but still parse the valid statements
    CHECK(!parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    // Should have parsed at least the valid var y = 2
    CHECK(event.body.body.size() >= 1);
}

TEST_CASE("Error Recovery - bad statement then good statement") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { 123 ; var y = 2; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    // Should have parsed the valid var y = 2 after recovery
    bool foundVarY = false;
    for (const auto &stmt : event.body.body) {
        if (std::holds_alternative<JunoPL::VarDeclaration>(stmt->statement)) {
            const auto &var = std::get<JunoPL::VarDeclaration>(stmt->statement);
            if (var.identifier == "y") foundVarY = true;
        }
    }
    CHECK(foundVarY);
}

TEST_CASE("Error Recovery - multiple bad statements") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { 123 ; 456 ; var y = 2; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    // Should have multiple errors
    CHECK(parseOutput.errors.size() >= 2);
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    // Should still parse the valid statement
    CHECK(event.body.body.size() >= 1);
}

TEST_CASE("Error Recovery - recovery to semicolon") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { var x = ; ; var y = 2; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    bool foundVarY = false;
    for (const auto &stmt : event.body.body) {
        if (std::holds_alternative<JunoPL::VarDeclaration>(stmt->statement)) {
            const auto &var = std::get<JunoPL::VarDeclaration>(stmt->statement);
            if (var.identifier == "y") foundVarY = true;
        }
    }
    CHECK(foundVarY);
}

TEST_CASE("Error Recovery - call statement missing do") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode(
        "program test; on start() { Game.delay(5); var y = 2; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    REQUIRE(!parseOutput.errors.empty());
    // The message names the fix rather than the assignment operator
    const std::string &message = parseOutput.errors.at(0).message();
    CHECK(message.find("Missing \"do\"") != std::string::npos);
    CHECK(message.find("do Game.delay(5)") != std::string::npos);
    // The caret belongs on the identifier, where do would be inserted
    CHECK(parseOutput.errors.at(0).token().value == "Game");

    REQUIRE(parseOutput.root);
    const auto &event =
        std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    bool foundVarY = false;
    for (const auto &stmt : event.body.body) {
        if (std::holds_alternative<JunoPL::VarDeclaration>(stmt->statement)) {
            const auto &var = std::get<JunoPL::VarDeclaration>(stmt->statement);
            if (var.identifier == "y") foundVarY = true;
        }
    }
    CHECK(foundVarY);
}

TEST_CASE("Error Recovery - unqualified call statement missing do") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { Game(5); }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    REQUIRE(!parseOutput.errors.empty());
    const std::string &message = parseOutput.errors.at(0).message();
    CHECK(message.find("Missing \"do\"") != std::string::npos);
    CHECK(message.find("do Game(5)") != std::string::npos);
}

namespace {
bool hasEventVariable(const JunoPL::EventNode &event,
                      const std::string &name) {
    for (const auto &stmt : event.body.body) {
        if (std::holds_alternative<JunoPL::VarDeclaration>(stmt->statement)) {
            const auto &var = std::get<JunoPL::VarDeclaration>(stmt->statement);
            if (var.identifier == name) return true;
        }
    }
    return false;
}
} // namespace

TEST_CASE("Error Recovery - partial body on missing closing brace") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { var a = 1;");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    CHECK(hasEventVariable(event, "a"));
}

TEST_CASE("Error Recovery - missing semicolon before closing brace") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { var a = 1; var b = 2 } "
                              "on stop() { }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 2);

    const auto &startEvent =
        std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    CHECK(hasEventVariable(startEvent, "a"));
    CHECK(std::holds_alternative<JunoPL::EventNode>(
        parseOutput.root->body.at(1)));
}

TEST_CASE("Error Recovery - missing semicolon before next statement") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler
        .setSourceCode("program test; on start() { var a = 1 var b = 2; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    CHECK(hasEventVariable(event, "b"));
}

TEST_CASE("Error Recovery - suppress cascading errors per statement") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { var x = ; var y = ; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.size() == 2);
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    CHECK(event.body.body.empty());
}

TEST_CASE("Error Recovery - progress on stray tokens") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { } }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.size() == 1);
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);
    CHECK(std::holds_alternative<JunoPL::EventNode>(
        parseOutput.root->body.at(0)));
}

TEST_CASE("Error Recovery - bad expression in func call") {
    JunoPL::Tests::FileHandlerTest fileHandler;
    fileHandler.setSourceCode("program test; on start() { do doStuff(; var y = 2; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    bool foundVarY = false;
    for (const auto &stmt : event.body.body) {
        if (std::holds_alternative<JunoPL::VarDeclaration>(stmt->statement)) {
            const auto &var = std::get<JunoPL::VarDeclaration>(stmt->statement);
            if (var.identifier == "y") foundVarY = true;
        }
    }
    CHECK(foundVarY);
}
