#include "doctest.h"
#include <algorithm>
#include <ostream>
#include <string>
#include <vector>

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

TEST_CASE("Metadata - lexer keyword spellings match the catalog") {
    std::vector<std::string> expected;
    for (const auto &keyword : JunoPL::keywords()) {
        expected.emplace_back(keyword.text);
    }
    std::sort(expected.begin(), expected.end());
    CHECK(JunoPL::keywordSpellings() == expected);
}

TEST_CASE("Metadata - completion catalog accessors") {
    std::size_t keywordCount = 0;
    for (const auto category : {JunoPL::KeywordCategory::TOP_LEVEL,
                                JunoPL::KeywordCategory::STATEMENT,
                                JunoPL::KeywordCategory::EXPRESSION}) {
        const auto span = JunoPL::keywordsIn(category);
        CHECK_FALSE(span.empty());
        for (const auto &keyword : span) {
            CHECK(keyword.category == category);
        }
        keywordCount += span.size();
    }
    CHECK(keywordCount == JunoPL::keywords().size());

    REQUIRE_FALSE(JunoPL::events().empty());
    for (const auto &event : JunoPL::events()) {
        CHECK_FALSE(event.junoName.empty());
        CHECK_FALSE(event.xmlEvent.empty());
        CHECK_FALSE(event.xmlStyle.empty());
        const auto found = JunoPL::findEvent(event.junoName);
        REQUIRE(found.has_value());
        CHECK(found->xmlEvent == event.xmlEvent);
        CHECK(found->xmlStyle == event.xmlStyle);
    }

    REQUIRE_FALSE(JunoPL::emitTargets().empty());
    for (const auto &target : JunoPL::emitTargets()) {
        CHECK_FALSE(target.name.empty());
    }

    REQUIRE_FALSE(JunoPL::qualifiers().empty());
    for (const auto &qualifier : JunoPL::qualifiers()) {
        CHECK_FALSE(qualifier.name.empty());
        CHECK_FALSE(qualifier.docs.empty());
    }

    CHECK(JunoPL::kDataName == "data");
}

TEST_CASE("Metadata - qualifier enum matches the catalog") {
    const std::vector<JunoPL::Qualifier> allEnumValues = {
        JunoPL::Qualifier::COMMON,
        JunoPL::Qualifier::MATH,
        JunoPL::Qualifier::STRINGS,
        JunoPL::Qualifier::INPUT,
        JunoPL::Qualifier::LISTS,
        JunoPL::Qualifier::VECTOR,
        JunoPL::Qualifier::GAME,
        JunoPL::Qualifier::CRAFT,
        JunoPL::Qualifier::PART,
        JunoPL::Qualifier::CAMERA,
        JunoPL::Qualifier::NAV,
        JunoPL::Qualifier::ALTITUDE,
        JunoPL::Qualifier::VELOCITY,
        JunoPL::Qualifier::ORBIT,
        JunoPL::Qualifier::PLANET,
        JunoPL::Qualifier::ATMOSPHERE,
        JunoPL::Qualifier::FUEL,
        JunoPL::Qualifier::TIME,
        JunoPL::Qualifier::PERFORMANCE,
        JunoPL::Qualifier::TERRAIN,
        JunoPL::Qualifier::LISTOP,
        JunoPL::Qualifier::RAYCAST,
        JunoPL::Qualifier::TARGET,
        JunoPL::Qualifier::MISC,
        JunoPL::Qualifier::SOCKET,
    };

    std::vector<JunoPL::Qualifier> metadataIds;
    for (const auto &qualifier : JunoPL::qualifiers()) {
        if (std::find(metadataIds.begin(), metadataIds.end(), qualifier.id) ==
            metadataIds.end()) {
            metadataIds.push_back(qualifier.id);
        }
    }

    CHECK(metadataIds.size() == allEnumValues.size() - 1);
    for (const auto &qualifier : allEnumValues) {
        if (qualifier == JunoPL::Qualifier::COMMON) {
            CHECK(std::find(metadataIds.begin(), metadataIds.end(), qualifier) ==
                  metadataIds.end());
            continue;
        }
        CHECK(std::find(metadataIds.begin(), metadataIds.end(), qualifier) !=
              metadataIds.end());
    }
}
