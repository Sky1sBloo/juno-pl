#include "doctest.h"
#include <string>
#include <variant>

import junopl.lexer;
import junopl.lexer.tokens;
import junopl.parser;
import junopl.parser.nodes;

TEST_CASE("Parser Program - program name only") {
    std::string fileHandler;
    fileHandler = ("program myApp;");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    CHECK(parseOutput.root->programName == "myApp");
    CHECK(parseOutput.root->body.empty());
}

TEST_CASE("Parser Program - with imports") {
    std::string fileHandler;
    fileHandler = ("program myApp; import \"utils.js\"; import \"math.js\";");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    CHECK(parseOutput.root->programName == "myApp");
    REQUIRE(parseOutput.root->body.size() == 2);
    CHECK(std::holds_alternative<JunoPL::ImportNode>(parseOutput.root->body.at(0)));
    CHECK(std::holds_alternative<JunoPL::ImportNode>(parseOutput.root->body.at(1)));
    CHECK(std::get<JunoPL::ImportNode>(parseOutput.root->body.at(0)).path == "utils.js");
    CHECK(std::get<JunoPL::ImportNode>(parseOutput.root->body.at(1)).path == "math.js");
}

TEST_CASE("Parser Program - missing program keyword") {
    std::string fileHandler;
    fileHandler = ("myApp;");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
}

TEST_CASE("Parser Program - missing semicolon after program name") {
    std::string fileHandler;
    fileHandler = ("program myApp import \"utils.js\";");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
}

TEST_CASE("Parser Program - empty input") {
    std::string fileHandler;
    fileHandler = ("");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(!parseOutput.errors.empty());
}
