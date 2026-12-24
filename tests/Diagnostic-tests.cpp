#include "doctest.h"
#include <string>

import junopl.lexer;
import junopl.lexer.error;
import junopl.lexer.tokens;
import junopl.parser;
import junopl.parser.error;
import junopl.diagnostics.diagnostic;
import junopl.tests.filehandler;

TEST_CASE("LexerError converts to Diagnostic") {
    JunoPL::LexerError error{7, JunoPL::LexerError::Type::InvalidCharacter, 2,
                             4, "Invalid character: @"};

    const JunoPL::Diagnostic diagnostic = error.toDiagnostic();
    CHECK(diagnostic.message == "Invalid character: @");
    CHECK(diagnostic.severity == JunoPL::Diagnostic::Severity::Error);
    CHECK(diagnostic.fileId == 7);
    CHECK(diagnostic.loc.line == 2);
    CHECK(diagnostic.loc.colStart == 4);
    CHECK(diagnostic.loc.colEnd == 4);

    // The constructor without a file id still converts, with an unknown file.
    JunoPL::LexerError legacy{JunoPL::LexerError::Type::UnclosedToken, 5, 1,
                              "Unclosed token on EOF"};
    CHECK(legacy.toDiagnostic().fileId == -1);
}

TEST_CASE("Lexer stamps its file id onto error diagnostics") {
    JunoPL::Tests::FileHandlerTest invalidChar("@");
    JunoPL::Lexer lexer;
    auto output = lexer.tokenize(invalidChar, 12);
    REQUIRE(!output.errors.empty());
    CHECK(output.errors.at(0).fileId() == 12);
    CHECK(output.errors.at(0).toDiagnostic().fileId == 12);

    JunoPL::Tests::FileHandlerTest unclosedString("\"missing end");
    JunoPL::Lexer::Output stringOutput = lexer.tokenize(unclosedString, 13);
    REQUIRE(!stringOutput.errors.empty());
    CHECK(stringOutput.errors.at(0).type() ==
          JunoPL::LexerError::Type::UnclosedToken);
    CHECK(stringOutput.errors.at(0).toDiagnostic().fileId == 13);
}

TEST_CASE("ParserError converts to Diagnostic") {
    const JunoPL::Token token{JunoPL::TokenType::NUM, "123", 3, 5, 8};
    JunoPL::ParserError error =
        JunoPL::ParserError::UnexpectedToken(token, JunoPL::TokenType::IDENT);
    error.setFileId(9);

    const JunoPL::Diagnostic diagnostic = error.toDiagnostic();
    CHECK(diagnostic.message == error.message());
    CHECK(diagnostic.severity == JunoPL::Diagnostic::Severity::Error);
    CHECK(diagnostic.fileId == 9);
    CHECK(diagnostic.loc.line == 3);
    CHECK(diagnostic.loc.colStart == 5);
    CHECK(diagnostic.loc.colEnd == 8);

    JunoPL::ParserError empty{JunoPL::ParserError::Type::EMPTY_TOKENS,
                              "Parser token list is empty", 4};
    const JunoPL::Diagnostic emptyDiagnostic = empty.toDiagnostic();
    CHECK(emptyDiagnostic.message == "Parser token list is empty");
    CHECK(emptyDiagnostic.fileId == 4);
    CHECK_FALSE(emptyDiagnostic.loc.isValid());
}

TEST_CASE("Parser stamps its file id onto error diagnostics") {
    JunoPL::Tests::FileHandlerTest fileHandler(
        "program test; on start() { 123; }");
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 42);
    REQUIRE(!parseOutput.errors.empty());
    for (const auto &error : parseOutput.errors) {
        CHECK(error.fileId() == 42);
        const JunoPL::Diagnostic diagnostic = error.toDiagnostic();
        CHECK(diagnostic.fileId == 42);
        CHECK(diagnostic.severity == JunoPL::Diagnostic::Severity::Error);
        CHECK(diagnostic.message == error.message());
    }
    CHECK(parseOutput.errors.at(0).toDiagnostic().loc.line == 0);
}
