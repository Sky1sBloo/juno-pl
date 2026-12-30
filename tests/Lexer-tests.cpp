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

TEST_CASE("Lexer comments and documentation") {
    std::string source =
        "/// doc line\n"
        "/// second line\n"
        "instr add() {}\n"
        "/** block doc */\n"
        "var x = 1;\n"
        "// ordinary\n"
        "/* ordinary block */\n"
        "/**/\n"
        "var y = 2; /// trailing\n"
        "/**\n"
        " * multi line\n"
        " */\n"
        "var z = 3;\n";

    JunoPL::Lexer lexer;
    auto output = lexer.tokenize(source, 5);
    REQUIRE(output.errors.empty());
    REQUIRE(output.tokens.comments().size() == 8);
    REQUIRE(output.tokens.size() == 21);

    const auto &comments = output.tokens.comments();

    CHECK(comments[0].kind == JunoPL::Comment::Kind::LINE);
    CHECK(comments[0].isDoc);
    CHECK(comments[0].text == " doc line");
    CHECK(comments[0].locRange.fileId == 5);
    CHECK(comments[0].locRange.start.line == 0);
    CHECK(comments[0].locRange.end.line == 0);

    CHECK(comments[1].kind == JunoPL::Comment::Kind::LINE);
    CHECK(comments[1].isDoc);
    CHECK(comments[1].text == " second line");
    CHECK(comments[1].locRange.start.line == 1);

    CHECK(comments[2].kind == JunoPL::Comment::Kind::BLOCK);
    CHECK(comments[2].isDoc);
    CHECK(comments[2].text == " block doc ");
    CHECK(comments[2].locRange.start.line == 3);
    CHECK(comments[2].locRange.end.line == 3);

    CHECK(comments[3].kind == JunoPL::Comment::Kind::LINE);
    CHECK_FALSE(comments[3].isDoc);
    CHECK(comments[3].text == " ordinary");

    CHECK(comments[4].kind == JunoPL::Comment::Kind::BLOCK);
    CHECK_FALSE(comments[4].isDoc);
    CHECK(comments[4].text == " ordinary block ");

    CHECK(comments[5].kind == JunoPL::Comment::Kind::BLOCK);
    CHECK_FALSE(comments[5].isDoc);
    CHECK(comments[5].text.empty());

    // A trailing doc comment is not standalone, so it is not documentation.
    CHECK(comments[6].kind == JunoPL::Comment::Kind::LINE);
    CHECK_FALSE(comments[6].isDoc);
    CHECK(comments[6].text == " trailing");

    CHECK(comments[7].kind == JunoPL::Comment::Kind::BLOCK);
    CHECK(comments[7].isDoc);
    CHECK(comments[7].locRange.start.line == 9);
    CHECK(comments[7].locRange.end.line == 11);
    CHECK(comments[7].text.find("multi line") != std::string::npos);
}

TEST_CASE("Lexer doc comment at EOF without newline") {
    std::string source = "/// final docs";
    JunoPL::Lexer lexer;
    auto output = lexer.tokenize(source, 9);
    REQUIRE(output.errors.empty());
    REQUIRE(output.tokens.size() == 0);
    REQUIRE(output.tokens.comments().size() == 1);
    const auto &comment = output.tokens.comments()[0];
    CHECK(comment.kind == JunoPL::Comment::Kind::LINE);
    CHECK(comment.isDoc);
    CHECK(comment.text == " final docs");
    CHECK(comment.locRange.fileId == 9);
    CHECK(comment.locRange.start.line == 0);
    CHECK(comment.locRange.end.line == 0);
    CHECK(comment.locRange.end.colEnd == 14);
}

TEST_CASE("Lexer token ranges are half-open byte ranges") {
    SUBCASE("Single-character saved tokens") {
        std::string source = ";()";
        JunoPL::Lexer lexer;
        auto output = lexer.tokenize(source);
        REQUIRE(output.errors.empty());
        REQUIRE(output.tokens.size() == 3);
        for (std::size_t i = 0; i < output.tokens.size(); ++i) {
            const auto &loc = output.tokens.at(i).loc;
            CHECK(loc.colStart == static_cast<int>(i));
            CHECK(loc.colEnd == static_cast<int>(i + 1));
        }
    }

    SUBCASE("Replay-saved identifiers") {
        std::string source = "foo bar";
        JunoPL::Lexer lexer;
        auto output = lexer.tokenize(source);
        REQUIRE(output.errors.empty());
        REQUIRE(output.tokens.size() == 2);
        CHECK(output.tokens.at(0).loc.colStart == 0);
        CHECK(output.tokens.at(0).loc.colEnd == 3);
        CHECK(output.tokens.at(1).loc.colStart == 4);
        CHECK(output.tokens.at(1).loc.colEnd == 7);
    }

    SUBCASE("Inferred multi-character operators") {
        std::string source = "a<=b";
        JunoPL::Lexer lexer;
        auto output = lexer.tokenize(source);
        REQUIRE(output.errors.empty());
        REQUIRE(output.tokens.size() == 3);
        CHECK(output.tokens.at(1).type == JunoPL::TokenType::OP_COMP_LESS_EQ);
        CHECK(output.tokens.at(1).loc.colStart == 1);
        CHECK(output.tokens.at(1).loc.colEnd == 3);
    }

    SUBCASE("Non-ASCII strings and comments track byte columns") {
        std::string source = "\"hé😀\" // hé😀\n/*é😀*/";
        JunoPL::Lexer lexer;
        auto output = lexer.tokenize(source, 3);
        REQUIRE(output.errors.empty());
        REQUIRE(output.tokens.size() == 1);
        CHECK(output.tokens.at(0).value == "hé😀");
        CHECK(output.tokens.at(0).loc.line == 0);
        CHECK(output.tokens.at(0).loc.colStart == 1);
        CHECK(output.tokens.at(0).loc.colEnd == 8);

        REQUIRE(output.tokens.comments().size() == 2);
        const auto &lineComment = output.tokens.comments()[0];
        CHECK(lineComment.locRange.start.line == 0);
        CHECK(lineComment.locRange.start.colStart == 10);
        CHECK(lineComment.locRange.end.line == 0);
        CHECK(lineComment.locRange.end.colEnd == 20);

        const auto &blockComment = output.tokens.comments()[1];
        CHECK(blockComment.locRange.start.line == 1);
        CHECK(blockComment.locRange.start.colStart == 0);
        CHECK(blockComment.locRange.end.line == 1);
        CHECK(blockComment.locRange.end.colEnd == 10);
    }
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