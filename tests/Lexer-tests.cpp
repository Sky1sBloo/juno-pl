#include "doctest.h"
#include <string>

import junopl.lexer;
import junopl.lexer.tokens;
import junopl.lexer.error;

TEST_CASE("Lexer Number Test") {
    std::string fileHandler;
    SUBCASE("Integer") {
        fileHandler = ("1");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::NUM);
        CHECK(output.tokens.at(0).value == "1");
    }

    SUBCASE("Decimal") {
        fileHandler = ("1.02");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::NUM);
        CHECK(output.tokens.at(0).value == "1.02");
    }
}

TEST_CASE("Identifier Test") {
    std::string fileHandler;
    SUBCASE("Character start") {
        fileHandler = ("random9vValue");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::IDENT);
    }

    SUBCASE("Underscore start") {
        fileHandler = ("_identX");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::IDENT);
    }

    SUBCASE("Multi") {
        fileHandler = ("_identX9 r9");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 2);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::IDENT);
        CHECK(output.tokens.at(1).type == JunoPL::TokenType::IDENT);
    }

    SUBCASE("Keyword") {
        fileHandler = ("_identX9 program import");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 3);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::IDENT);
        CHECK(output.tokens.at(1).type == JunoPL::TokenType::K_PROGRAM);
        CHECK(output.tokens.at(2).type == JunoPL::TokenType::K_IMPORT);
    }

    SUBCASE("Script keyword") {
        fileHandler = ("to script craft nearby");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 4);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::K_TO);
        CHECK(output.tokens.at(1).type == JunoPL::TokenType::K_SCRIPT);
        CHECK(output.tokens.at(2).type == JunoPL::TokenType::K_CRAFT);
        CHECK(output.tokens.at(3).type == JunoPL::TokenType::K_NEARBY);
    }
}

TEST_CASE("Lexer Operator Test") {
    std::string fileHandler;

    SUBCASE("Single character operators") {
        fileHandler = ("+ - * / = ; ( ) [ ] { } % . : ?");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 16);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::OP_PLUS);
        CHECK(output.tokens.at(1).type == JunoPL::TokenType::OP_MINUS);
        CHECK(output.tokens.at(2).type == JunoPL::TokenType::OP_MULT);
        CHECK(output.tokens.at(3).type == JunoPL::TokenType::OP_DIVIDE);
        CHECK(output.tokens.at(4).type == JunoPL::TokenType::OP_EQUAL);
        CHECK(output.tokens.at(5).type == JunoPL::TokenType::OP_SEMICOLON);
        CHECK(output.tokens.at(6).type == JunoPL::TokenType::OP_PAR_OP);
        CHECK(output.tokens.at(7).type == JunoPL::TokenType::OP_PAR_CLO);
        CHECK(output.tokens.at(8).type == JunoPL::TokenType::OP_BRAC_OP);
        CHECK(output.tokens.at(9).type == JunoPL::TokenType::OP_BRAC_CLO);
        CHECK(output.tokens.at(10).type == JunoPL::TokenType::OP_CBRAC_OP);
        CHECK(output.tokens.at(11).type == JunoPL::TokenType::OP_CBRAC_CLO);
        CHECK(output.tokens.at(12).type == JunoPL::TokenType::OP_MOD);
        CHECK(output.tokens.at(13).type == JunoPL::TokenType::OP_DOT);
        CHECK(output.tokens.at(14).type == JunoPL::TokenType::OP_COLON);
        CHECK(output.tokens.at(15).type == JunoPL::TokenType::OP_QUESTION);
    }

    SUBCASE("Comparison operators") {
        fileHandler = ("a<=b>=c<d>e");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 9);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::IDENT);
        CHECK(output.tokens.at(1).type == JunoPL::TokenType::OP_COMP_LESS_EQ);
        CHECK(output.tokens.at(2).type == JunoPL::TokenType::IDENT);
        CHECK(output.tokens.at(3).type ==
              JunoPL::TokenType::OP_COMP_GREATER_EQ);
        CHECK(output.tokens.at(4).type == JunoPL::TokenType::IDENT);
        CHECK(output.tokens.at(5).type == JunoPL::TokenType::OP_COMP_LESS);
        CHECK(output.tokens.at(6).type == JunoPL::TokenType::IDENT);
        CHECK(output.tokens.at(7).type == JunoPL::TokenType::OP_COMP_GREATER);
        CHECK(output.tokens.at(8).type == JunoPL::TokenType::IDENT);
    }
}

TEST_CASE("Lexer String Test") {
    std::string fileHandler;

    SUBCASE("Simple string") {
        fileHandler = ("\"hello\"");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::STR);
        CHECK(output.tokens.at(0).value == "hello");
    }

    SUBCASE("String with spaces and escapes") {
        fileHandler = ("\"say \\\"hi\\\" now\"");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::STR);
        CHECK(output.tokens.at(0).value == "say \\\"hi\\\" now");
    }

    SUBCASE("Unclosed string") {
        fileHandler = ("\"missing end");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK_FALSE(output.errors.empty());
        REQUIRE(output.tokens.empty());
        CHECK(output.errors.at(0).type() ==
              JunoPL::LexerError::Type::UnclosedToken);
    }
}

TEST_CASE("Lexer stamps file id onto tokens") {
    std::string fileHandler;
    fileHandler = ("var x = 1;");

    JunoPL::Lexer lexer;
    auto output = lexer.tokenize(fileHandler, 17);
    REQUIRE(output.errors.empty());
    REQUIRE(output.tokens.size() == 5);
    for (std::size_t i = 0; i < output.tokens.size(); ++i) {
        CHECK(output.tokens.at(i).loc.fileId == 17);
    }

    std::string defaultSource;
    defaultSource = ("var x = 1;");
    auto defaultOutput = lexer.tokenize(defaultSource);
    REQUIRE(defaultOutput.tokens.size() == 5);
    CHECK(defaultOutput.tokens.at(0).loc.fileId == -1);
}

TEST_CASE("Lexer EOF Test") {
    std::string fileHandler;
    SUBCASE("No whitespace") {
        fileHandler = ("123");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::NUM);
    }

    SUBCASE("With whitespace") {
        fileHandler = ("123 ");
        JunoPL::Lexer lexer;
        JunoPL::Lexer::Output output = lexer.tokenize(fileHandler);

        CHECK(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).type == JunoPL::TokenType::NUM);
    }
}