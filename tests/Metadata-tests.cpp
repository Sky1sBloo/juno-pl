#include "doctest.h"
#include <string>

import junopl.lexer.tokens;
import junopl.lexer.tokens.identifier;
import junopl.metadata;

TEST_CASE("Metadata - lexer recognizes every metadata keyword") {
    for (const auto &keyword : JunoPL::keywords()) {
        const auto type = JunoPL::getKeyword(std::string(keyword.text));
        REQUIRE(type.has_value());
        CHECK(*type != JunoPL::TokenType::IDENT);
        CHECK(*type != JunoPL::TokenType::UNKNOWN);
    }
}

TEST_CASE("Metadata - inferToken resolves metadata keywords") {
    for (const auto &keyword : JunoPL::keywords()) {
        CHECK(JunoPL::inferToken(std::string(keyword.text)) ==
              JunoPL::getKeyword(std::string(keyword.text)).value());
    }
}

TEST_CASE("Metadata - only Socket requires socketsMod") {
    for (const auto &qualifier : JunoPL::qualifiers()) {
        CHECK(qualifier.requiresSocketsMod ==
              (qualifier.id == JunoPL::Qualifier::SOCKET));
    }
}
