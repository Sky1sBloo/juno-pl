#include "doctest.h"
#include <filesystem>
#include <string>
#include <vector>

import junopl.lexer;
import junopl.parser;
import junopl.parser.nodes;
import junopl.semantic;
import junopl.diagnostics.diagnostic;
import junopl.diagnostics.sourcefile;

namespace {
std::vector<JunoPL::Diagnostic> analyze(const std::string &source,
                                        bool socketsMod = false) {
    std::string fileHandler;
    fileHandler = (source);

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    return analyzer.analyze(*parseOutput.root, socketsMod);
}
} // namespace

TEST_CASE("Semantic - valid standard library calls") {
    // Instructions with and without the do keyword
    CHECK(
        analyze("program test; on start() { do Game.delay(1); }").empty());
    CHECK(analyze("program test; on start() { do Game.delay(1); }").empty());
    CHECK(analyze("program test; on start() { do Game.flightLog(\"hi\", true); }")
              .empty());
    CHECK(analyze("program test; on start() { do Game.localLog(\"hi\"); }")
              .empty());
    CHECK(
        analyze("program test; on start() { do Craft.lockPrograde(); }").empty());

    // Instruction vs expression forms of the same name
    CHECK(analyze("program test; on start() { do Input.throttle(0.5); }").empty());
    CHECK(analyze("program test; on start() { var t = Input.throttle(); }")
              .empty());
    CHECK(analyze("program test; on start() { var t = Input.slider(1); }")
              .empty());

    // Expressions
    CHECK(
        analyze("program test; on start() { var x = Math.abs(-1); }").empty());
    CHECK(analyze("program test; on start() { var x = Math.atan2(1, 2); }")
              .empty());
    CHECK(analyze("program test; on start() { var s = String.join(\"a\", "
                  "\"b\", \"c\"); }")
              .empty());
    CHECK(analyze("program test; on start() { var v = Vector.vec(1, 2, 3); }")
              .empty());
    CHECK(analyze("program test; on start() { var n = "
                  "Vector.vecX(Vector.vec(1, 2, 3)); }")
              .empty());
    CHECK(analyze("program test; on start() { var a = Altitude.getAGL(); }")
              .empty());
    CHECK(
        analyze("program test; on start() { var f = Game.frequencyOf(4, 4); }")
            .empty());
    CHECK(analyze(
              "program test; on start() { var p = Planet.radius(\"Earth\"); }")
              .empty());

    // Overloaded arities
    CHECK(analyze("program test; on start() { var v = Vector.vec(1, 2, 3); "
                  "do Camera.targetOffset(v); }")
              .empty());
    CHECK(analyze("program test; on start() { do Camera.targetOffset(1, 2, 3); }")
              .empty());
    CHECK(
        analyze("program test; on start() { var n = Craft.name(); }").empty());
    CHECK(analyze("program test; on start() { var n = Craft.name(\"other\"); }")
              .empty());

    // Qualified list operations
    CHECK(analyze("program test; on start() { list items = [1]; "
                  "do Lists.insert(items, 3); }")
              .empty());
    CHECK(analyze("program test; on start() { list items = [1]; "
                  "do Lists.insert(items, 3, 4, 5); }")
              .empty());
    CHECK(analyze("program test; on start() { list items = [1]; "
                  "var n = Lists.length(items); }")
              .empty());
}

TEST_CASE("Semantic - arity diagnostics") {
    auto tooMany = analyze("program test; on start() { do Game.delay(1, 2); }");
    REQUIRE(tooMany.size() == 1);
    CHECK(tooMany[0].message == "'Game.delay' expects 1 argument, got 2");

    auto tooFew = analyze("program test; on start() { do Game.beep(440, 1); }");
    REQUIRE(tooFew.size() == 1);
    CHECK(tooFew[0].message == "'Game.beep' expects 3 arguments, got 2");

    auto insert = analyze("program test; on start() { list items = [1]; "
                          "do Lists.insert(items); }");
    REQUIRE(insert.size() == 1);
    CHECK(insert[0].message ==
          "'Lists.insert' expects at least 2 arguments, got 1");

    auto join =
        analyze("program test; on start() { var s = String.join(\"a\"); }");
    REQUIRE(join.size() == 1);
    CHECK(join[0].message ==
          "'String.join' expects at least 2 arguments, got 1");

    auto targetOffset =
        analyze("program test; on start() { do Camera.targetOffset(1, 2); }");
    REQUIRE(targetOffset.size() == 1);
    CHECK(targetOffset[0].message ==
          "'Camera.targetOffset' expects 1 argument or 3 arguments, got 2");
}

TEST_CASE("Semantic - unknown and misused calls") {
    auto unknown = analyze("program test; on start() { do Game.noSuch(1); }");
    REQUIRE(unknown.size() == 1);
    CHECK(unknown[0].message ==
          "'Game.noSuch' is not defined in the standard library");

    // Receiver-style list calls (items.insert) are not part of the language
    std::string fileHandler;
    fileHandler = ("program test; on start() { list items = [1]; "
                              "items.insert(3); }");
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());
    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);
    REQUIRE(!parseOutput.errors.empty());

    // An instruction used as an expression is rejected
    auto wrongOp =
        analyze("program test; on start() { var x = Game.delay(1); }");
    REQUIRE(wrongOp.size() == 1);
    CHECK(wrongOp[0].message ==
          "'Game.delay' is not defined in the standard library");
}

TEST_CASE("Semantic - data is a built-in list in handlers") {
    CHECK(analyze("program test; on message(a) { do Game.display(data[1]); }")
              .empty());
    CHECK(analyze("program test; receive 10809(port) { "
                  "do Game.display(data[1]); }")
              .empty());

    auto global = analyze("program test; var x = data[1];");
    REQUIRE(global.size() == 1);
    CHECK(global[0].message == "'data' is not defined");

    std::string source =
        "program test;\non message(a) { do Game.display(data[1]); }";
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 4);
    REQUIRE(lexOutput.errors.empty());
    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 4);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    REQUIRE(analyzer.analyze(*parseOutput.root).empty());
    bool foundData = false;
    for (const auto &scope : analyzer.scopes()) {
        if (auto it = scope.symbols.find("data"); it != scope.symbols.end()) {
            foundData = true;
            CHECK(it->second.kind == JunoPL::Symbol::Kind::List);
            CHECK(it->second.declaredAt.fileId == 4);
        }
    }
    CHECK(foundData);

    const auto visible = analyzer.symbolsAtPosition(4, 1, 30);
    REQUIRE(visible.contains("data"));
    CHECK(visible.at("data").kind == JunoPL::Symbol::Kind::List);
}

TEST_CASE("Semantic - Socket qualifier requires socketsMod") {
    const std::string source =
        "program test; on start() { do Socket.start(10809, 2048); }";

    auto disabled = analyze(source);
    REQUIRE(disabled.size() == 1);
    CHECK(disabled[0].message ==
          "'Socket' requires socketsMod to be enabled in config.json");
    CHECK(analyze(source, true).empty());

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 6);
    REQUIRE(lexOutput.errors.empty());
    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 6);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    analyzer.collect(*parseOutput.root, false);
    CHECK_FALSE(analyzer.isQualifierAvailable("Socket"));
    CHECK_FALSE(analyzer.isQualifierAvailable("Unknown"));
    CHECK(analyzer.isQualifierAvailable("Game"));
    analyzer.collect(*parseOutput.root, true);
    CHECK(analyzer.isQualifierAvailable("Socket"));
}

TEST_CASE("Semantic - diagnostics carry file id from source locations") {
    std::string fileHandler;
    fileHandler = ("program test; on start() { var x = unknownVar; }");

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler, 23);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 23);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    auto diagnostics = analyzer.analyze(*parseOutput.root);
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].fileId == 23);
    CHECK(diagnostics[0].loc.fileId == 23);
    CHECK(diagnostics[0].loc.line == 0);
}

TEST_CASE("Semantic - collected scope tree") {
    std::string source = R"(
program test;
var global = 1;
instr foo(arg) {
    var local = arg;
}
on start() {
    while (true) {
        var inside = 1;
        break;
    }
}
)";
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 5);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 5);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    REQUIRE(analyzer.analyze(*parseOutput.root).empty());

    const auto &scopes = analyzer.scopes();
    REQUIRE(scopes.size() >= 6);
    CHECK(scopes[0].parent == -1);
    CHECK(scopes[0].range.fileId == 5);
    CHECK(scopes[0].symbols.contains("global"));
    CHECK(scopes[0].symbols.contains("foo"));

    bool foundForLoop = false;
    bool foundFunctionBody = false;
    for (const auto &scope : scopes) {
        if (scope.parent >= 0) {
            CHECK(scope.parent < static_cast<int>(scopes.size()));
        }
        if (scope.symbols.contains("inside")) {
            foundForLoop = true;
            CHECK(scope.range.fileId == 5);
            CHECK(scope.range.start.isValid());
            CHECK(scope.range.end.isValid());
            CHECK(scope.parent >= 0);
            const auto &parent = scopes[static_cast<std::size_t>(scope.parent)];
            CHECK(parent.symbols.contains("start") == false);
        }
        if (scope.symbols.contains("local")) {
            foundFunctionBody = true;
            CHECK(scope.parent >= 0);
            const auto &parent = scopes[static_cast<std::size_t>(scope.parent)];
            CHECK(parent.symbols.contains("arg"));
        }
    }
    CHECK(foundForLoop);
    CHECK(foundFunctionBody);
}

TEST_CASE("Semantic - symbols at position") {
    std::string source = "program test;\n"
                         "var global = 1;\n"
                         "instr foo(param) {\n"
                         "    var before = 1;\n"
                         "    var after = 2;\n"
                         "    var use = before;\n"
                         "}\n"
                         "var hoisted = global;\n";

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 7);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 7);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    REQUIRE(analyzer.analyze(*parseOutput.root).empty());

    // Inside foo's body, before "var after" is declared.
    auto beforeAfter = analyzer.symbolsAtPosition(7, 4, 0);
    CHECK(beforeAfter.contains("param"));
    CHECK(beforeAfter.contains("before"));
    CHECK_FALSE(beforeAfter.contains("after"));
    CHECK_FALSE(beforeAfter.contains("use"));
    // Top-level symbols are hoisted and visible regardless of source order.
    CHECK(beforeAfter.contains("global"));
    CHECK(beforeAfter.contains("foo"));
    CHECK(beforeAfter.contains("hoisted"));

    // After "var after = 2;" has been declared.
    auto afterAfter = analyzer.symbolsAtPosition(7, 4, 20);
    CHECK(afterAfter.contains("after"));
    CHECK_FALSE(afterAfter.contains("use"));

    // After "var use = before;".
    auto afterUse = analyzer.symbolsAtPosition(7, 5, 20);
    CHECK(afterUse.contains("after"));
    CHECK(afterUse.contains("use"));

    // A position in another file has no matching scope.
    CHECK(analyzer.symbolsAtPosition(99, 4, 20).empty());
}

TEST_CASE("Semantic - symbol metadata") {
    std::string source = "program test;\n"
                         "/// Adds values.\n"
                         "instr add(a) {\n"
                         "    /// Local value.\n"
                         "    var local = a;\n"
                         "}\n"
                         "/** Twice. */\n"
                         "expr twice(x) x + x;\n"
                         "/// A value.\n"
                         "var value = 1;\n"
                         "list items = [1];\n"
                         "/// Event docs.\n"
                         "on start(flag) {\n"
                         "    do Game.display(flag);\n"
                         "}\n";

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 3);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 3);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    std::vector<JunoPL::SourceFile> files(4);
    files[3].path = "/tmp/demo.juno";

    JunoPL::SemanticAnalyzer analyzer;
    REQUIRE(analyzer.analyze(*parseOutput.root, files).empty());
    REQUIRE(!analyzer.scopes().empty());

    const auto &global = analyzer.scopes().front().symbols;

    const auto &add = global.at("add");
    CHECK(add.kind == JunoPL::Symbol::Kind::Instruction);
    CHECK(add.arity == 1);
    CHECK(add.parameters == std::vector<std::string>{"a"});
    CHECK(add.fileName == "/tmp/demo.juno");
    CHECK(add.declaredAt.fileId == 3);
    CHECK(add.docs == "Adds values.");

    const auto &twice = global.at("twice");
    CHECK(twice.kind == JunoPL::Symbol::Kind::Expression);
    CHECK(twice.arity == 1);
    CHECK(twice.parameters == std::vector<std::string>{"x"});
    CHECK(twice.docs == "Twice.");

    const auto &value = global.at("value");
    CHECK(value.kind == JunoPL::Symbol::Kind::Variable);
    CHECK(value.docs == "A value.");

    const auto &items = global.at("items");
    CHECK(items.kind == JunoPL::Symbol::Kind::List);
    CHECK(items.docs.empty());

    const auto &start = global.at("start");
    CHECK(start.kind == JunoPL::Symbol::Kind::Event);
    CHECK(start.arity == 1);
    CHECK(start.parameters == std::vector<std::string>{"flag"});
    CHECK(start.docs == "Event docs.");

    bool foundParameter = false;
    bool foundLocal = false;
    for (const auto &scope : analyzer.scopes()) {
        if (auto it = scope.symbols.find("a"); it != scope.symbols.end()) {
            foundParameter = it->second.kind == JunoPL::Symbol::Kind::Parameter;
            CHECK(it->second.fileName == "/tmp/demo.juno");
            CHECK(it->second.docs.empty());
        }
        if (auto it = scope.symbols.find("local"); it != scope.symbols.end()) {
            foundLocal = it->second.kind == JunoPL::Symbol::Kind::Variable;
            CHECK(it->second.fileName == "/tmp/demo.juno");
            CHECK(it->second.docs == "Local value.");
        }
        if (auto it = scope.symbols.find("flag"); it != scope.symbols.end()) {
            CHECK(it->second.kind == JunoPL::Symbol::Kind::Parameter);
            CHECK(it->second.docs.empty());
        }
    }
    CHECK(foundParameter);
    CHECK(foundLocal);
}

TEST_CASE("Semantic - collect without validation and reset") {
    std::string source = "program test;\n"
                         "var value = unknown;\n"
                         "instr foo() {\n"
                         "    do Game.delay(1, 2);\n"
                         "    var local = 1;\n"
                         "    var local = 2;\n"
                         "}\n";

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 2);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 2);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    analyzer.collect(*parseOutput.root);
    REQUIRE(!analyzer.scopes().empty());
    CHECK(analyzer.scopes().front().symbols.contains("value"));
    CHECK(analyzer.scopes().front().symbols.contains("foo"));
    CHECK(analyzer.symbolsAtPosition(2, 4, 10).contains("local"));
    CHECK(analyzer.symbolsAtPosition(2, 4, 10).contains("value"));

    analyzer.reset();
    CHECK(analyzer.scopes().empty());
    CHECK(analyzer.symbolsAtPosition(2, 4, 10).empty());

    auto diagnostics = analyzer.validate(*parseOutput.root);
    REQUIRE(diagnostics.size() == 3);
    CHECK(diagnostics[0].message == "'unknown' is not defined");
    CHECK(diagnostics[1].message ==
          "'Game.delay' expects 1 argument, got 2");
    CHECK(diagnostics[2].message == "'local' is already declared in this scope");
    CHECK(!analyzer.scopes().empty());
}

TEST_CASE("Semantic - multiple handlers for the same event are allowed") {
    CHECK(analyze(
              "program test;\n"
              "on start() { var first = 1; }\n"
              "on start() { var second = 2; }\n"
              "on customEvent(a) { do Game.delay(a); }\n"
              "on customEvent(a) { do Game.delay(a); }\n")
              .empty());

    // Event handler names still cannot collide with non-event declarations.
    auto collision = analyze(
        "program test;\n"
        "var start = 1;\n"
        "on start() { }\n");
    REQUIRE(collision.size() == 1);
    CHECK(collision[0].message == "'start' is already declared in this scope");
}

TEST_CASE("Semantic - orbit script parse") {
    std::string fileHandler;
    fileHandler = (R"(
program orbit_circularize;

var targetAp = 100000;
var targetPe = 100000;
var burnDone = false;

instr circularize() {
    var ap = Orbit.ap();
    var pe = Orbit.pe();
    var ecc = Orbit.eccentricity();

    if (ecc < 0.01) {
        do Game.display("Orbit already circular");
        burnDone = true;
    } elif (ap > targetAp) {
        // Apoapsis too high; burn retrograde at periapsis
        do Craft.lockPrograde();
        do Craft.pitchTo(0);
        do Input.throttle(1.0);
        do Game.delay(5.0);
        do Input.throttle(0.0);
        burnDone = true;
    } elif (pe < targetPe) {
        // Periapsis too low; burn prograde at apoapsis
        do Craft.lockPrograde();
        do Craft.pitchTo(0);
        do Input.throttle(1.0);
        do Game.delay(8.0);
        do Input.throttle(0.0);
        burnDone = true;
    } else {
        do Game.display("Adjusting orbit...");
    }
}

on start() {
    do Game.display("Orbit circularization started");
    do Game.delay(2.0);

    while (not burnDone) {
        do circularize();
        do Game.delay(1.0);
    }

    do Craft.lockNone();
    do Game.display("Circularization complete");
    do Game.beep(880, 0.5, 1.0);
}
)");
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());
    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);
}

TEST_CASE("Lexer - line comments") {
    std::string fileHandler;
    fileHandler = (R"(
program test;
// this is a line comment
var x = 5; // inline comment
on start() {
    // another comment
    var y = 10;
}
)");
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());
}

TEST_CASE("Lexer - block comments") {
    std::string fileHandler;
    fileHandler = (R"(
program test;
/* this is a block comment */
var x = 5; /* inline comment */
on start() {
    /* multi
       line
       comment */
    var y = 10;
}
)");
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(fileHandler);
    REQUIRE(lexOutput.errors.empty());
}

TEST_CASE("Semantic - resolve exact identifier and collected references") {
    std::string source = "program test;\n"
                         "var global = 1;\n"
                         "instr foo(param) {\n"
                         "    var local = param;\n"
                         "    var x = 1;\n"
                         "    if (true) {\n"
                         "        var x = 2;\n"
                         "        x = x + local;\n"
                         "    }\n"
                         "    var y = x;\n"
                         "    do Game.delay(y);\n"
                         "    do foo(global);\n"
                         "}\n"
                         "on start(flag) {\n"
                         "    var z = flag;\n"
                         "    var missing = nope;\n"
                         "}\n";

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 9);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 9);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    auto diagnostics = analyzer.analyze(*parseOutput.root);
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].message == "'nope' is not defined");

    // Declarations resolve to themselves.
    auto globalDecl = analyzer.resolveAtPosition(9, 1, 4);
    REQUIRE(globalDecl.has_value());
    CHECK(globalDecl->isDeclaration());
    CHECK(globalDecl->name == "global");
    CHECK(globalDecl->scopeIndex == 0);
    REQUIRE(globalDecl->symbol.has_value());
    CHECK(globalDecl->symbol->kind == JunoPL::Symbol::Kind::Variable);

    // Uses resolve to the same declaration as the declaration itself.
    auto globalUse = analyzer.resolveAtPosition(9, 11, 12);
    REQUIRE(globalUse.has_value());
    CHECK_FALSE(globalUse->isDeclaration());
    CHECK(globalUse->name == "global");
    CHECK(globalUse->kind == JunoPL::ReferenceKind::Value);
    CHECK(globalUse->scopeIndex == globalDecl->scopeIndex);

    // Parameters resolve at both declaration and use sites.
    auto paramDecl = analyzer.resolveAtPosition(9, 2, 10);
    REQUIRE(paramDecl.has_value());
    CHECK(paramDecl->isDeclaration());
    CHECK(paramDecl->symbol.has_value());
    CHECK(paramDecl->symbol->kind == JunoPL::Symbol::Kind::Parameter);
    auto paramUse = analyzer.resolveAtPosition(9, 3, 18);
    REQUIRE(paramUse.has_value());
    CHECK(paramUse->scopeIndex == paramDecl->scopeIndex);
    CHECK(paramUse->kind == JunoPL::ReferenceKind::Value);

    // Shadowed names resolve to the declaration visible at each use.
    auto outerXDecl = analyzer.resolveAtPosition(9, 4, 8);
    auto innerXDecl = analyzer.resolveAtPosition(9, 6, 12);
    REQUIRE(outerXDecl.has_value());
    REQUIRE(innerXDecl.has_value());
    CHECK(outerXDecl->isDeclaration());
    CHECK(innerXDecl->isDeclaration());
    CHECK(innerXDecl->scopeIndex != outerXDecl->scopeIndex);

    auto innerXAssign = analyzer.resolveAtPosition(9, 7, 8);
    auto innerXUse = analyzer.resolveAtPosition(9, 7, 12);
    auto outerXUse = analyzer.resolveAtPosition(9, 9, 12);
    REQUIRE(innerXAssign.has_value());
    REQUIRE(innerXUse.has_value());
    REQUIRE(outerXUse.has_value());
    CHECK(innerXAssign->kind == JunoPL::ReferenceKind::Assignment);
    CHECK(innerXAssign->scopeIndex == innerXDecl->scopeIndex);
    CHECK(innerXUse->scopeIndex == innerXDecl->scopeIndex);
    CHECK(outerXUse->scopeIndex == outerXDecl->scopeIndex);

    // Unqualified instructions/calls resolve to user symbols.
    auto fooDecl = analyzer.resolveAtPosition(9, 2, 6);
    auto fooCall = analyzer.resolveAtPosition(9, 11, 8);
    REQUIRE(fooDecl.has_value());
    REQUIRE(fooCall.has_value());
    CHECK(fooDecl->isDeclaration());
    CHECK(fooCall->kind == JunoPL::ReferenceKind::Instruction);
    CHECK(fooCall->scopeIndex == fooDecl->scopeIndex);
    REQUIRE(fooCall->symbol.has_value());
    CHECK(fooCall->symbol->kind == JunoPL::Symbol::Kind::Instruction);

    // Qualified calls resolve to the standard library at the method name.
    auto delay = analyzer.resolveAtPosition(9, 10, 13);
    REQUIRE(delay.has_value());
    CHECK(delay->name == "delay");
    CHECK(delay->qualifier == "Game");
    CHECK(delay->kind == JunoPL::ReferenceKind::Instruction);
    CHECK_FALSE(delay->symbol.has_value());
    REQUIRE(delay->stdlib.has_value());
    CHECK(delay->stdlib->identifier == "delay");
    CHECK(delay->isResolved());
    CHECK_FALSE(analyzer.resolveAtPosition(9, 10, 7).has_value());

    // Event parameters use their own declaration locations.
    auto eventParamDecl = analyzer.resolveAtPosition(9, 13, 10);
    auto eventParamUse = analyzer.resolveAtPosition(9, 14, 13);
    REQUIRE(eventParamDecl.has_value());
    REQUIRE(eventParamUse.has_value());
    CHECK(eventParamDecl->isDeclaration());
    CHECK(eventParamUse->scopeIndex == eventParamDecl->scopeIndex);

    // Unresolved uses are still collected so diagnostics/linters can see them.
    auto unresolved = analyzer.resolveAtPosition(9, 15, 19);
    REQUIRE(unresolved.has_value());
    CHECK(unresolved->name == "nope");
    CHECK_FALSE(unresolved->isResolved());
    CHECK_FALSE(unresolved->symbol.has_value());
    CHECK_FALSE(unresolved->stdlib.has_value());

    // Non-identifier positions do not resolve.
    CHECK_FALSE(analyzer.resolveAtPosition(9, 1, 0).has_value());  // `var`
    CHECK_FALSE(analyzer.resolveAtPosition(9, 0, 0).has_value());  // `program`
    CHECK_FALSE(analyzer.resolveAtPosition(99, 1, 4).has_value()); // other file

    // The collected table is in source order and includes both declarations
    // and uses, resolved and unresolved.
    const auto &references = analyzer.references();
    CHECK(references.size() > 15);
    for (std::size_t i = 1; i < references.size(); ++i) {
        const auto &previous = references[i - 1].loc;
        const auto &current = references[i].loc;
        CHECK(previous.fileId <= current.fileId);
        if (previous.fileId == current.fileId) {
            CHECK(previous.line <= current.line);
            if (previous.line == current.line) {
                CHECK(previous.colStart <= current.colStart);
            }
        }
    }
    bool sawDeclaration = false;
    bool sawUnresolved = false;
    for (const auto &reference : references) {
        sawDeclaration |= reference.isDeclaration();
        sawUnresolved |= !reference.isResolved();
    }
    CHECK(sawDeclaration);
    CHECK(sawUnresolved);

    // collect() also builds references without emitting diagnostics.
    JunoPL::SemanticAnalyzer collectOnly;
    collectOnly.collect(*parseOutput.root);
    auto collectedUnresolved = collectOnly.resolveAtPosition(9, 15, 19);
    REQUIRE(collectedUnresolved.has_value());
    CHECK(collectedUnresolved->name == "nope");
    CHECK_FALSE(collectedUnresolved->isResolved());
    CHECK(collectOnly.references().size() == references.size());

    // reset() clears the reference table.
    analyzer.reset();
    CHECK(analyzer.references().empty());
    CHECK_FALSE(analyzer.resolveAtPosition(9, 1, 4).has_value());
}

TEST_CASE("Semantic - user callable kind and arity checks") {
    CHECK(analyze(R"(
program test;
instr add(a, b) {
    var sum = a + b;
}
expr twice(x) x + x;
on start() {
    do add(1, 2);
    var n = twice(3) + twice(4);
    do Game.display(n);
}
)").empty());

    auto tooFewInstruction =
        analyze("program test; instr add(a, b) { } on start() { do add(1); }");
    REQUIRE(tooFewInstruction.size() == 1);
    CHECK(tooFewInstruction[0].message ==
          "'add' expects 2 arguments, got 1");

    auto tooManyInstruction =
        analyze("program test; instr add(a) { } on start() { do add(1, 2); }");
    REQUIRE(tooManyInstruction.size() == 1);
    CHECK(tooManyInstruction[0].message ==
          "'add' expects 1 argument, got 2");

    auto wrongExpressionArity = analyze(
        "program test; expr twice(x, y) x + y; "
        "on start() { var n = twice(1); }");
    REQUIRE(wrongExpressionArity.size() == 1);
    CHECK(wrongExpressionArity[0].message ==
          "'twice' expects 2 arguments, got 1");

    auto wrongExpressionArityTooMany = analyze(
        "program test; expr twice(x) x + x; "
        "on start() { var n = twice(1, 2); }");
    REQUIRE(wrongExpressionArityTooMany.size() == 1);
    CHECK(wrongExpressionArityTooMany[0].message ==
          "'twice' expects 1 argument, got 2");

    auto variableAsInstruction =
        analyze("program test; var x = 1; on start() { do x(); }");
    REQUIRE(variableAsInstruction.size() == 1);
    CHECK(variableAsInstruction[0].message == "'x' is not an instruction");

    auto expressionAsInstruction =
        analyze("program test; expr value() 1; on start() { do value(); }");
    REQUIRE(expressionAsInstruction.size() == 1);
    CHECK(expressionAsInstruction[0].message ==
          "'value' is not an instruction");

    auto variableAsExpression =
        analyze("program test; var x = 1; on start() { var y = x(); }");
    REQUIRE(variableAsExpression.size() == 1);
    CHECK(variableAsExpression[0].message == "'x' is not an expression");

    auto instructionAsExpression =
        analyze("program test; instr act() { } "
                "on start() { var y = act(); }");
    REQUIRE(instructionAsExpression.size() == 1);
    CHECK(instructionAsExpression[0].message ==
          "'act' is not an expression");

    auto undefinedInstruction =
        analyze("program test; on start() { do missing(); }");
    REQUIRE(undefinedInstruction.size() == 1);
    CHECK(undefinedInstruction[0].message == "'missing' is not defined");

    auto undefinedExpression =
        analyze("program test; on start() { var y = missing(); }");
    REQUIRE(undefinedExpression.size() == 1);
    CHECK(undefinedExpression[0].message == "'missing' is not defined");
}

TEST_CASE("Semantic - list index requires a list") {
    CHECK(analyze("program test; list nums = [1]; "
                  "on start() { var y = nums[0]; nums[0] = 2; }")
              .empty());

    auto nonListRead =
        analyze("program test; var x = 1; on start() { var y = x[0]; }");
    REQUIRE(nonListRead.size() == 1);
    CHECK(nonListRead[0].message == "'x' is not a list");

    auto nonListWrite =
        analyze("program test; on start() { var x = 1; x[0] = 2; }");
    REQUIRE(nonListWrite.size() == 1);
    CHECK(nonListWrite[0].message == "'x' is not a list");
}

TEST_CASE("Semantic - break only inside loops") {
    CHECK(analyze("program test; on start() { "
                  "while true { break; } "
                  "repeat 2 { break; } "
                  "for i from 0 to 3 by 1 { break; } }")
              .empty());

    auto outside = analyze("program test; on start() { break; }");
    REQUIRE(outside.size() == 1);
    CHECK(outside[0].message == "'break' is only allowed inside a loop");

    auto insideConditional =
        analyze("program test; on start() { if (true) { break; } }");
    REQUIRE(insideConditional.size() == 1);
    CHECK(insideConditional[0].message ==
          "'break' is only allowed inside a loop");

    auto afterLoop = analyze(
        "program test; on start() { while true { break; } break; }");
    REQUIRE(afterLoop.size() == 1);
    CHECK(afterLoop[0].message == "'break' is only allowed inside a loop");

    auto insideFunction =
        analyze("program test; instr stop() { break; }");
    REQUIRE(insideFunction.size() == 1);
    CHECK(insideFunction[0].message ==
          "'break' is only allowed inside a loop");
}

TEST_CASE("Semantic - custom expression and receive parameter locations") {
    std::string source = "program test;\n"
                         "expr twice(value) value + value;\n"
                         "receive 10809(port, msg) {\n"
                         "    var first = port;\n"
                         "    var second = msg;\n"
                         "}\n";

    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 12);
    REQUIRE(lexOutput.errors.empty());

    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 12);
    REQUIRE(parseOutput.errors.empty());
    REQUIRE(parseOutput.root);

    JunoPL::SemanticAnalyzer analyzer;
    REQUIRE(analyzer.analyze(*parseOutput.root).empty());

    auto exprParamDecl = analyzer.resolveAtPosition(12, 1, 11);
    auto exprParamUse = analyzer.resolveAtPosition(12, 1, 18);
    REQUIRE(exprParamDecl.has_value());
    REQUIRE(exprParamUse.has_value());
    CHECK(exprParamDecl->isDeclaration());
    CHECK(exprParamDecl->name == "value");
    CHECK(exprParamDecl->symbol.has_value());
    CHECK(exprParamDecl->symbol->kind ==
          JunoPL::Symbol::Kind::Parameter);
    CHECK(exprParamUse->scopeIndex == exprParamDecl->scopeIndex);

    auto receivePortDecl = analyzer.resolveAtPosition(12, 2, 14);
    auto receiveMsgDecl = analyzer.resolveAtPosition(12, 2, 20);
    auto receivePortUse = analyzer.resolveAtPosition(12, 3, 16);
    auto receiveMsgUse = analyzer.resolveAtPosition(12, 4, 17);
    REQUIRE(receivePortDecl.has_value());
    REQUIRE(receiveMsgDecl.has_value());
    REQUIRE(receivePortUse.has_value());
    REQUIRE(receiveMsgUse.has_value());
    CHECK(receivePortDecl->isDeclaration());
    CHECK(receiveMsgDecl->isDeclaration());
    CHECK(receivePortDecl->name == "port");
    CHECK(receiveMsgDecl->name == "msg");
    CHECK(receivePortDecl->symbol.has_value());
    CHECK(receiveMsgDecl->symbol.has_value());
    CHECK(receivePortDecl->symbol->kind ==
          JunoPL::Symbol::Kind::Parameter);
    CHECK(receiveMsgDecl->symbol->kind ==
          JunoPL::Symbol::Kind::Parameter);
    CHECK(receivePortUse->scopeIndex == receivePortDecl->scopeIndex);
    CHECK(receiveMsgUse->scopeIndex == receiveMsgDecl->scopeIndex);
}
