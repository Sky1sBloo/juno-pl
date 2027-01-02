#include "doctest.h"
#include <string>
#include <string_view>
#include <utility>
#include <vector>

import junopl.diagnostics.sourcefile;
import junopl.lexer;
import junopl.lsp.symbols;
import junopl.parser;
import junopl.semantic;

namespace {

using JunoPL::Lsp::FeatureInput;
using JunoPL::Lsp::SignatureHelpResult;
using JunoPL::SemanticAnalyzer;
using JunoPL::SourceFile;

std::vector<std::string> splitLines(std::string_view text) {
    std::vector<std::string> lines;
    if (text.empty()) {
        lines.emplace_back();
        return lines;
    }
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = text.find('\n', start);
        const std::size_t stop =
            end == std::string_view::npos ? text.size() : end;
        std::string line(text.substr(start, stop - start));
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
        if (end == std::string_view::npos) {
            break;
        }
        start = end + 1;
    }
    if (!text.empty() && text.back() == '\n') {
        lines.emplace_back();
    }
    return lines;
}

struct ParsedSource {
    std::string source;
    int fileId = 0;
    std::vector<SourceFile> files;
    SemanticAnalyzer analyzer;

    explicit ParsedSource(std::string text, int id = 0)
        : source(std::move(text)), fileId(id) {
        JunoPL::Lexer lexer;
        auto lexOutput = lexer.tokenize(source, fileId);
        JunoPL::Parser parser;
        auto parseOutput = parser.parse(lexOutput.tokens, fileId);

        SourceFile file;
        file.path = "test.juno";
        file.sourceLines = splitLines(source);
        files.push_back(std::move(file));
        if (parseOutput.root) {
            analyzer.collect(*parseOutput.root, files);
        }
    }

    FeatureInput input(int line, int byteColumn,
                       bool socketsMod = false) const {
        FeatureInput input;
        input.text = source;
        input.documentPath = "test.juno";
        input.fileId = fileId;
        input.line = line;
        input.byteColumn = byteColumn;
        input.socketsMod = socketsMod;
        input.analyzer = &analyzer;
        input.files = &files;
        return input;
    }
};

FeatureInput inputAfter(const ParsedSource &parsed,
                        const std::string &needle, std::size_t start = 0,
                        bool socketsMod = false) {
    const std::size_t pos = parsed.source.find(needle, start);
    REQUIRE(pos != std::string::npos);
    const std::size_t cursor = pos + needle.size();
    int line = 0;
    int column = 0;
    for (std::size_t i = 0; i < cursor; ++i) {
        if (parsed.source[i] == '\n') {
            ++line;
            column = 0;
        } else {
            ++column;
        }
    }
    return parsed.input(line, column, socketsMod);
}

} // namespace

TEST_CASE("SignatureHelp - stdlib instruction and expression signatures") {
    const std::string source =
        "program test;\n"
        "/// Greets someone.\n"
        "instr greet(who, times) {\n"
        "  do Game.delay(times);\n"
        "}\n"
        "expr twice(value) value + value;\n"
        "on start(param) {\n"
        "  do Game.delay(1);\n"
        "  do Game.beep(100, 200, 300);\n"
        "  var a = Math.abs(param);\n"
        "  var j = String.join(\"a\", \"b\", \"c\");\n"
        "  var bad = Unknown.missing(param);\n"
        "  var missingCall = notDefined(param);\n"
        "}\n";
    ParsedSource parsed(source);

    // Instruction signature after `do`, including named parameter metadata.
    const auto delay =
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "do Game.delay("));
    REQUIRE(delay.has_value());
    REQUIRE(delay->signatures.size() == 1);
    CHECK(delay->signatures[0].label == "Game.delay(seconds)");
    REQUIRE(delay->signatures[0].parameters.size() == 1);
    CHECK(delay->signatures[0].parameters[0].label == "seconds");
    CHECK(delay->signatures[0].parameters[0].documentation ==
          "Duration in seconds.");
    CHECK(delay->signatures[0].documentation.find("Pauses the program") !=
          std::string::npos);
    CHECK(delay->signatures[0].documentation.find("1 argument") !=
          std::string::npos);
    CHECK(delay->arities == "1 argument");
    CHECK(delay->activeParameter == 0);

    // Expression signature and synthetic parameter names for unnamed params.
    const auto abs =
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "var a = Math.abs("));
    REQUIRE(abs.has_value());
    CHECK(abs->signatures[0].label == "Math.abs(arg1)");
    CHECK(abs->activeParameter == 0);

    // Active parameter advances with top-level commas.
    const auto beep =
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "do Game.beep(100, "));
    REQUIRE(beep.has_value());
    CHECK(beep->signatures[0].label == "Game.beep(arg1, arg2, arg3)");
    CHECK(beep->activeParameter == 1);
    const auto beepLast = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do Game.beep(100, 200, "));
    REQUIRE(beepLast.has_value());
    CHECK(beepLast->activeParameter == 2);

    // Variadic signatures expose the trailing `...` parameter and clamp
    // beyond it.
    const auto join = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "var j = String.join(\"a\", \"b\", "));
    REQUIRE(join.has_value());
    REQUIRE(join->signatures[0].parameters.size() == 3);
    CHECK(join->signatures[0].parameters[2].label == "...");
    CHECK(join->arities == "at least 2 arguments");
    CHECK(join->activeParameter == 2);

    // Not inside a call, unknown qualifiers, unqualified missing callables.
    CHECK_FALSE(JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "var a = "))
                    .has_value());
    CHECK_FALSE(
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "Unknown.missing("))
            .has_value());
    CHECK_FALSE(JunoPL::Lsp::signatureHelpAt(
                    inputAfter(parsed, "var missingCall = notDefined("))
                    .has_value());
}

TEST_CASE("SignatureHelp - operation context and multi-signature overloads") {
    const std::string source =
        "program test;\n"
        "on start() {\n"
        "  do Camera.targetOffset(1);\n"
        "  do Camera.targetOffset(1, 2, 3);\n"
        "  do Input.throttle(0.5);\n"
        "  var throttle = Input.throttle();\n"
        "  var offset = Camera.targetOffset();\n"
        "  do Game.frequencyOf(1, 2);\n"
        "}\n";
    ParsedSource parsed(source);

    const auto target =
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "do Camera.targetOffset("));
    REQUIRE(target.has_value());
    REQUIRE(target->signatures.size() == 2);
    CHECK(target->signatures[0].label == "Camera.targetOffset(arg1)");
    CHECK(target->signatures[1].label ==
          "Camera.targetOffset(arg1, arg2, arg3)");
    CHECK(target->arities == "1 argument or 3 arguments");
    CHECK(target->activeSignature == 0);
    CHECK(target->activeParameter == 0);

    // The three-argument overload becomes active once three arguments are
    // being supplied.
    const auto targetThree = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do Camera.targetOffset(1, 2, "));
    REQUIRE(targetThree.has_value());
    CHECK(targetThree->activeSignature == 1);
    CHECK(targetThree->activeParameter == 2);

    // Same name, different operation contexts.
    const auto throttleInstruction = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do Input.throttle("));
    REQUIRE(throttleInstruction.has_value());
    CHECK(throttleInstruction->signatures[0].label ==
          "Input.throttle(arg1)");
    CHECK(throttleInstruction->arities == "1 argument");

    const auto throttleExpression = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "var throttle = Input.throttle("));
    REQUIRE(throttleExpression.has_value());
    CHECK(throttleExpression->signatures[0].label == "Input.throttle()");
    CHECK(throttleExpression->arities == "0 arguments");

    const auto offsetExpression = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "var offset = Camera.targetOffset("));
    REQUIRE(offsetExpression.has_value());
    CHECK(offsetExpression->signatures[0].label ==
          "Camera.targetOffset()");

    // A name registered only as an expression is not offered in a `do` call.
    CHECK_FALSE(JunoPL::Lsp::signatureHelpAt(
                    inputAfter(parsed, "do Game.frequencyOf("))
                    .has_value());
}

TEST_CASE("SignatureHelp - nested calls and grouping parentheses") {
    const std::string source =
        "program test;\n"
        "on start(param) {\n"
        "  do Game.beep(1, Math.abs(param), 3);\n"
        "  do Game.beep(1, (param + 2), 3);\n"
        "}\n";
    ParsedSource parsed(source);

    // Innermost unclosed call wins, and remains an expression even inside a
    // `do` instruction argument list.
    const auto inner = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do Game.beep(1, Math.abs("));
    REQUIRE(inner.has_value());
    CHECK(inner->signatures[0].label == "Math.abs(arg1)");
    CHECK(inner->arities == "1 argument");

    // After the inner call closes, the outer call regains focus and its
    // comma count ignores commas nested inside the inner call.
    const auto outer = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do Game.beep(1, Math.abs(param), "));
    REQUIRE(outer.has_value());
    CHECK(outer->signatures[0].label == "Game.beep(arg1, arg2, arg3)");
    CHECK(outer->activeParameter == 2);

    // Parenthesized expression is skipped and commas inside it are ignored.
    const auto grouping = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do Game.beep(1, (param + 2), "));
    REQUIRE(grouping.has_value());
    CHECK(grouping->signatures[0].label == "Game.beep(arg1, arg2, arg3)");
    CHECK(grouping->activeParameter == 2);
    const auto insideGrouping = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do Game.beep(1, (param + "));
    REQUIRE(insideGrouping.has_value());
    CHECK(insideGrouping->signatures[0].label ==
          "Game.beep(arg1, arg2, arg3)");
    CHECK(insideGrouping->activeParameter == 1);
}

TEST_CASE("SignatureHelp - user-defined callables") {
    const std::string source =
        "program test;\n"
        "/// Greets someone.\n"
        "instr greet(who, times) {\n"
        "  do Game.delay(times);\n"
        "}\n"
        "/// Doubles a value.\n"
        "expr twice(value) value + value;\n"
        "/// Fires a custom event.\n"
        "on custom(value) {\n"
        "}\n"
        "on start(param) {\n"
        "  do greet(param, 2);\n"
        "  var b = twice(param);\n"
        "  var q = greet(param, 2);\n"
        "  emit custom(param);\n"
        "}\n";
    ParsedSource parsed(source);

    const auto instruction =
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "do greet("));
    REQUIRE(instruction.has_value());
    REQUIRE(instruction->signatures.size() == 1);
    CHECK(instruction->signatures[0].label == "greet(who, times)");
    REQUIRE(instruction->signatures[0].parameters.size() == 2);
    CHECK(instruction->signatures[0].parameters[0].label == "who");
    CHECK(instruction->signatures[0].parameters[1].label == "times");
    CHECK(instruction->signatures[0].documentation.find("Greets someone.") !=
          std::string::npos);
    CHECK(instruction->signatures[0].documentation.find("Arity: 2") !=
          std::string::npos);
    CHECK(instruction->arities == "2 arguments");
    CHECK(instruction->activeParameter == 0);

    const auto instructionSecond = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do greet(param, "));
    REQUIRE(instructionSecond.has_value());
    CHECK(instructionSecond->activeParameter == 1);

    const auto expression =
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "var b = twice("));
    REQUIRE(expression.has_value());
    CHECK(expression->signatures[0].label == "twice(value)");
    CHECK(expression->arities == "1 argument");
    CHECK(expression->activeParameter == 0);

    const auto event =
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "emit custom("));
    REQUIRE(event.has_value());
    CHECK(event->signatures[0].label == "custom(value)");
    CHECK(event->arities == "1 argument");

    // Declaration parameter lists do not receive call signature help.
    CHECK_FALSE(
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "instr greet("))
            .has_value());

    // The wrong callable kind for the context is not shown.
    CHECK_FALSE(
        JunoPL::Lsp::signatureHelpAt(inputAfter(parsed, "var q = greet("))
            .has_value());
}

TEST_CASE("SignatureHelp - socketsMod gating") {
    const std::string source =
        "program test;\n"
        "on start() {\n"
        "  do Socket.start(10809, 2048);\n"
        "}\n";
    ParsedSource parsed(source);

    CHECK_FALSE(JunoPL::Lsp::signatureHelpAt(
                    inputAfter(parsed, "do Socket.start(", 0, false))
                    .has_value());
    const auto enabled = JunoPL::Lsp::signatureHelpAt(
        inputAfter(parsed, "do Socket.start(", 0, true));
    REQUIRE(enabled.has_value());
    CHECK(enabled->signatures[0].label == "Socket.start(arg1, arg2)");
    CHECK(enabled->arities == "2 arguments");
    CHECK(enabled->activeParameter == 0);
}
