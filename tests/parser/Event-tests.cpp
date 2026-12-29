#include "doctest.h"
#include <ostream>
#include <string>
#include <variant>

import junopl.lexer;
import junopl.lexer.tokens;
import junopl.metadata;
import junopl.parser;
import junopl.parser.nodes;
import junopl.parser.nodes.statements;

TEST_CASE("Parser Event - basic") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);
    REQUIRE(std::holds_alternative<JunoPL::EventNode>(parseOutput.root->body.at(0)));

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    CHECK(event.identifier == "start");
    CHECK(event.params.empty());
    CHECK(event.body.body.empty());
}

TEST_CASE("Parser Event - with params") {
    std::string fileHandler;
    fileHandler = ("program test; on myReceive(msg, sender) { }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    CHECK(event.identifier == "myReceive");
    REQUIRE(event.params.size() == 2);
    CHECK(event.params[0] == "msg");
    CHECK(event.params[1] == "sender");
}

TEST_CASE("Parser Receive - basic") {
    std::string fileHandler;
    fileHandler = ("program test; receive 10809(port, data) { }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);
    REQUIRE(std::holds_alternative<JunoPL::ReceiveSocketNode>(
        parseOutput.root->body.at(0)));

    const auto &recv =
        std::get<JunoPL::ReceiveSocketNode>(parseOutput.root->body.at(0));
    CHECK(recv.port == "10809");
    REQUIRE(recv.params.size() == 2);
    CHECK(recv.params[0] == "port");
    CHECK(recv.params[1] == "data");
    CHECK(recv.body.body.empty());
}

TEST_CASE("Parser Event - with body") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { var x = 1; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    CHECK(event.identifier == "start");
    REQUIRE(event.body.body.size() == 1);
}

TEST_CASE("Parser Emit - basic") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { emit myEvent(); }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
    REQUIRE(parseOutput.root->body.size() == 1);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    REQUIRE(event.body.body.size() == 1);
    REQUIRE(std::holds_alternative<JunoPL::EmitEvent>(event.body.body.at(0)->statement));

    const auto &emit = std::get<JunoPL::EmitEvent>(event.body.body.at(0)->statement);
    CHECK(emit.identifier == "myEvent");
    CHECK(emit.params.empty());
    CHECK(emit.option == JunoPL::EmitEvent::TO_SCRIPT);
}

TEST_CASE("Parser Emit - with params") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { emit sendMessage(\"hello\", 42); }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    const auto &emit = std::get<JunoPL::EmitEvent>(event.body.body.at(0)->statement);
    CHECK(emit.identifier == "sendMessage");
    REQUIRE(emit.params.size() == 2);
}

TEST_CASE("Parser Emit - to craft") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { emit ping() to craft; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    const auto &emit = std::get<JunoPL::EmitEvent>(event.body.body.at(0)->statement);
    CHECK(emit.option == JunoPL::EmitEvent::TO_CRAFT);
}

TEST_CASE("Parser Emit - to nearby") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { emit ping() to nearby; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    const auto &emit = std::get<JunoPL::EmitEvent>(event.body.body.at(0)->statement);
    CHECK(emit.option == JunoPL::EmitEvent::TO_NEARBY_CRAFTS);
}

TEST_CASE("Parser Emit - accepted targets match metadata") {
    CHECK(JunoPL::emitTargets().size() == 3);
    for (const auto &target : JunoPL::emitTargets()) {
        const std::string source = "program test; on start() { emit ping() to " +
                                   std::string(target.name) + "; }";
        JunoPL::Lexer lexer;
        auto lexOutput = lexer.tokenize(source);
        REQUIRE(lexOutput.errors.empty());
        JunoPL::Parser parser;
        auto parseOutput = parser.parse(lexOutput.tokens);
        REQUIRE(parseOutput.errors.empty());
        REQUIRE(parseOutput.root);
        const auto &event =
            std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
        const auto &emit =
            std::get<JunoPL::EmitEvent>(event.body.body.at(0)->statement);
        if (target.name == "script") {
            CHECK(emit.option == JunoPL::EmitEvent::TO_SCRIPT);
        } else if (target.name == "craft") {
            CHECK(emit.option == JunoPL::EmitEvent::TO_CRAFT);
        } else if (target.name == "nearby") {
            CHECK(emit.option == JunoPL::EmitEvent::TO_NEARBY_CRAFTS);
        } else {
            FAIL("Unexpected metadata emit target: " << target.name);
        }
    }
}

TEST_CASE("Parser Emit - unknown target is rejected") {
    const std::string source =
        "program test; on start() { emit ping() to unknown; }";
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source);
    REQUIRE(lexOutput.errors.empty());
    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);
    CHECK_FALSE(parseOutput.errors.empty());
}

TEST_CASE("Parser Emit - qualified identifier") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { emit module.send(); }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    const auto &emit = std::get<JunoPL::EmitEvent>(event.body.body.at(0)->statement);
    CHECK(emit.identifier == "module.send");
}

TEST_CASE("Parser Do - qualified identifier") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { do module.doStuff(); }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);

    CHECK(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    const auto &event = std::get<JunoPL::EventNode>(parseOutput.root->body.at(0));
    const auto &doInstr = std::get<JunoPL::DoInstruction>(event.body.body.at(0)->statement);
    CHECK(doInstr.qualifier == "module");
    CHECK(doInstr.identifier == "doStuff");
}
