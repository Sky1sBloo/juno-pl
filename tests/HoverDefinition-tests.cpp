#include "doctest.h"
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

import junopl.diagnostics.sourcefile;
import junopl.filesystemsource;
import junopl.lexer;
import junopl.lsp.symbols;
import junopl.moduleloader;
import junopl.parser;
import junopl.semantic;

namespace {

using JunoPL::Lsp::FeatureInput;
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

    FeatureInput input(int line, int byteColumn) const {
        FeatureInput input;
        input.text = source;
        input.documentPath = "test.juno";
        input.fileId = fileId;
        input.line = line;
        input.byteColumn = byteColumn;
        input.analyzer = &analyzer;
        input.files = &files;
        return input;
    }
};

std::pair<int, int> locate(const std::string &source, const std::string &needle,
                           std::size_t start = 0) {
    const std::size_t pos = source.find(needle, start);
    if (pos == std::string::npos) {
        return {-1, -1};
    }
    int line = 0;
    int column = 0;
    for (std::size_t i = 0; i < pos; ++i) {
        if (source[i] == '\n') {
            ++line;
            column = 0;
        } else {
            ++column;
        }
    }
    return {line, column};
}

FeatureInput inputAt(const ParsedSource &parsed, const std::string &needle,
                     std::size_t start = 0) {
    const auto pos = locate(parsed.source, needle, start);
    REQUIRE(pos.first >= 0);
    return parsed.input(pos.first, pos.second);
}

std::size_t after(const std::string &source, const std::string &needle) {
    const std::size_t pos = source.find(needle);
    REQUIRE(pos != std::string::npos);
    return pos + needle.size();
}

} // namespace

TEST_CASE("Hover - user symbols, stdlib calls, and keywords") {
    const std::string source =
        "program test;\n"
        "/// Global counter.\n"
        "var top = 1;\n"
        "list items = [1];\n"
        "/// Greets someone.\n"
        "instr greet(who) {\n"
        "  var local = who;\n"
        "  do Game.delay(local);\n"
        "}\n"
        "expr twice(value) value + value;\n"
        "on start(param) {\n"
        "  var x = top + param;\n"
        "  var z = twice(items[0]);\n"
        "  do greet(z);\n"
        "}\n";
    ParsedSource parsed(source);

    const auto topUse = inputAt(parsed, "top +");
    const auto topHover = JunoPL::Lsp::hoverAt(topUse);
    REQUIRE(topHover.has_value());
    CHECK(topHover->markdown.find("variable") != std::string::npos);
    CHECK(topHover->markdown.find("`top`") != std::string::npos);
    CHECK(topHover->markdown.find("Signature: `var top`") !=
          std::string::npos);
    CHECK(topHover->markdown.find("Declared in `test.juno`") !=
          std::string::npos);
    CHECK(topHover->markdown.find("line 3") != std::string::npos);
    CHECK(topHover->markdown.find("Global counter.") != std::string::npos);
    CHECK(topHover->range.start.line == topUse.line);
    CHECK(topHover->range.start.character ==
          topUse.byteColumn);
    CHECK(topHover->range.end.character == topUse.byteColumn + 3);

    // Declaration hover also resolves to the symbol.
    const auto topDeclHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "top = 1"));
    REQUIRE(topDeclHover.has_value());
    CHECK(topDeclHover->markdown.find("Global counter.") !=
          std::string::npos);

    const auto greetHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "greet(z)"));
    REQUIRE(greetHover.has_value());
    CHECK(greetHover->markdown.find("instruction") != std::string::npos);
    CHECK(greetHover->markdown.find("Signature: `instr greet(who)`") !=
          std::string::npos);
    CHECK(greetHover->markdown.find("Arity: 1") != std::string::npos);
    CHECK(greetHover->markdown.find("line 6") != std::string::npos);
    CHECK(greetHover->markdown.find("Greets someone.") != std::string::npos);

    const auto listHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "items[0]"));
    REQUIRE(listHover.has_value());
    CHECK(listHover->markdown.find("list") != std::string::npos);
    CHECK(listHover->markdown.find("Signature: `list items`") !=
          std::string::npos);

    const auto exprHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "twice(items"));
    REQUIRE(exprHover.has_value());
    CHECK(exprHover->markdown.find("expression") != std::string::npos);
    CHECK(exprHover->markdown.find("Signature: `expr twice(value)`") !=
          std::string::npos);
    CHECK(exprHover->markdown.find("Arity: 1") != std::string::npos);

    const auto localHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "local);"));
    REQUIRE(localHover.has_value());
    CHECK(localHover->markdown.find("variable") != std::string::npos);
    CHECK(localHover->markdown.find("`local`") != std::string::npos);
    CHECK(localHover->markdown.find("line 7") != std::string::npos);

    const auto paramHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "param;"));
    REQUIRE(paramHover.has_value());
    CHECK(paramHover->markdown.find("parameter") != std::string::npos);
    CHECK(paramHover->markdown.find("`param`") != std::string::npos);
    CHECK(paramHover->markdown.find("line 11") != std::string::npos);

    const auto delayInput = inputAt(parsed, "Game.delay");
    const auto delayPos = locate(source, "Game.delay");
    const auto delayHover =
        JunoPL::Lsp::hoverAt(parsed.input(delayPos.first, delayPos.second + 5));
    REQUIRE(delayHover.has_value());
    CHECK(delayHover->markdown.find("instruction") != std::string::npos);
    CHECK(delayHover->markdown.find("`Game.delay`") != std::string::npos);
    CHECK(delayHover->markdown.find("`Game.delay(seconds)`") !=
          std::string::npos);
    CHECK(delayHover->markdown.find("Pauses the program") !=
          std::string::npos);
    CHECK(delayHover->range.start.line == delayInput.line);
    CHECK(delayHover->range.start.character == delayInput.byteColumn + 5);
    CHECK(delayHover->range.end.character == delayInput.byteColumn + 10);

    const auto keywordHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "var top"));
    REQUIRE(keywordHover.has_value());
    CHECK(keywordHover->markdown.find("keyword") != std::string::npos);
    CHECK(keywordHover->markdown.find("`var`") != std::string::npos);
    CHECK(keywordHover->markdown.find("Declares a variable.") !=
          std::string::npos);
    CHECK(keywordHover->range.start.line == 2);
    CHECK(keywordHover->range.start.character == 0);
    CHECK(keywordHover->range.end.character == 3);

    // Comments/whitespace have no hover.
    CHECK_FALSE(JunoPL::Lsp::hoverAt(parsed.input(1, 0)).has_value());
}

TEST_CASE("Definition - locals, parameters, and top-level declarations") {
    const std::string source =
        "program test;\n"
        "var top = 1;\n"
        "list items = [1];\n"
        "instr greet(who) {\n"
        "  var local = who;\n"
        "  do Game.delay(local);\n"
        "}\n"
        "expr twice(value) value + value;\n"
        "on start(param) {\n"
        "  var x = top + param;\n"
        "  var z = twice(items[0]);\n"
        "  do greet(z);\n"
        "}\n";
    ParsedSource parsed(source);

    // Local variable definition points at its `var` declaration token.
    const auto localDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "local);"));
    REQUIRE(localDef.size() == 1);
    const auto localDecl = locate(source, "var local");
    CHECK(localDef[0].path.filename() == "test.juno");
    CHECK(localDef[0].range.start.line == localDecl.first);
    CHECK(localDef[0].range.start.character == localDecl.second);
    CHECK(localDef[0].range.end.character == localDecl.second + 3);

    // Parameter definitions use the parameter token, not the enclosing
    // instruction/event keyword.
    const auto paramDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "param;"));
    REQUIRE(paramDef.size() == 1);
    const auto paramDecl = locate(source, "param)");
    CHECK(paramDef[0].range.start.line == paramDecl.first);
    CHECK(paramDef[0].range.start.character == paramDecl.second);
    CHECK(paramDef[0].range.end.character == paramDecl.second + 5);

    const auto whoDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "who;"));
    REQUIRE(whoDef.size() == 1);
    const auto whoDecl = locate(source, "who)");
    CHECK(whoDef[0].range.start.line == whoDecl.first);
    CHECK(whoDef[0].range.start.character == whoDecl.second);
    CHECK(whoDef[0].range.end.character == whoDecl.second + 3);

    // Top-level variable, list, instruction, and expression declarations.
    const auto topDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "top +"));
    REQUIRE(topDef.size() == 1);
    const auto topDecl = locate(source, "var top");
    CHECK(topDef[0].range.start.line == topDecl.first);
    CHECK(topDef[0].range.start.character == topDecl.second);

    const auto itemsDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "items[0]"));
    REQUIRE(itemsDef.size() == 1);
    const auto itemsDecl = locate(source, "list items");
    CHECK(itemsDef[0].range.start.line == itemsDecl.first);
    CHECK(itemsDef[0].range.start.character == itemsDecl.second);

    const auto greetDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "greet(z)"));
    REQUIRE(greetDef.size() == 1);
    const auto greetDecl = locate(source, "instr greet");
    CHECK(greetDef[0].range.start.line == greetDecl.first);
    CHECK(greetDef[0].range.start.character == greetDecl.second);
    CHECK(greetDef[0].range.end.character == greetDecl.second + 5);

    const auto exprDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "twice(items"));
    REQUIRE(exprDef.size() == 1);
    const auto exprDecl = locate(source, "expr twice");
    CHECK(exprDef[0].range.start.line == exprDecl.first);
    CHECK(exprDef[0].range.start.character == exprDecl.second);
    CHECK(exprDef[0].range.end.character == exprDecl.second + 4);

    // Standard-library calls have no local source definition.
    const auto delayPos = locate(source, "Game.delay");
    CHECK(JunoPL::Lsp::definitionAt(
              parsed.input(delayPos.first, delayPos.second + 5))
              .empty());
}

TEST_CASE("Hover and definition distinguish shadowed names") {
    const std::string source =
        "program test;\n"
        "/// Outer value.\n"
        "var x = 1;\n"
        "on start() {\n"
        "  /// Inner value.\n"
        "  var x = 2;\n"
        "  var inner = x;\n"
        "}\n"
        "on update() {\n"
        "  var outer = x;\n"
        "}\n";
    ParsedSource parsed(source);

    const std::size_t innerNeedle = after(source, "inner =");
    const auto innerHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "x;", innerNeedle));
    REQUIRE(innerHover.has_value());
    CHECK(innerHover->markdown.find("Inner value.") != std::string::npos);
    CHECK(innerHover->markdown.find("Outer value.") == std::string::npos);

    const auto innerDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "x;", innerNeedle));
    REQUIRE(innerDef.size() == 1);
    const auto innerDecl = locate(source, "var x = 2");
    CHECK(innerDef[0].range.start.line == innerDecl.first);
    CHECK(innerDef[0].range.start.character == innerDecl.second);

    const std::size_t outerNeedle = after(source, "outer =");
    const auto outerHover =
        JunoPL::Lsp::hoverAt(inputAt(parsed, "x;", outerNeedle));
    REQUIRE(outerHover.has_value());
    CHECK(outerHover->markdown.find("Outer value.") != std::string::npos);
    CHECK(outerHover->markdown.find("Inner value.") == std::string::npos);

    const auto outerDef =
        JunoPL::Lsp::definitionAt(inputAt(parsed, "x;", outerNeedle));
    REQUIRE(outerDef.size() == 1);
    const auto outerDecl = locate(source, "var x = 1");
    CHECK(outerDef[0].range.start.line == outerDecl.first);
    CHECK(outerDef[0].range.start.character == outerDecl.second);
    CHECK(outerDef[0].range.start.line != innerDef[0].range.start.line);
}

TEST_CASE("Hover and definition convert positions to UTF-16 columns") {
    const std::string source =
        "program test;\n"
        "on start() {\n"
        "  var s = \"😀\"; var target = 1;\n"
        "  var use = target;\n"
        "}\n";
    ParsedSource parsed(source);

    const auto useInput = inputAt(parsed, "target;");
    const auto def = JunoPL::Lsp::definitionAt(useInput);
    REQUIRE(def.size() == 1);
    // The second `var` starts at byte column 18, but UTF-16 column 16 because
    // the emoji before it is 4 bytes / 2 UTF-16 code units.
    CHECK(def[0].range.start.line == 2);
    CHECK(def[0].range.start.character == 16);
    CHECK(def[0].range.end.character == 19);

    const auto declPos = locate(source, "var target");
    REQUIRE(declPos.second == 18);
    const auto hover = JunoPL::Lsp::hoverAt(parsed.input(declPos.first,
                                                         declPos.second));
    REQUIRE(hover.has_value());
    CHECK(hover->range.start.line == 2);
    CHECK(hover->range.start.character == 16);
    CHECK(hover->range.end.character == 19);
}

TEST_CASE("Definition - import strings resolve to the target file") {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "juno-hover-def-test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);

    const std::filesystem::path mainPath = root / "main.juno";
    const std::filesystem::path libPath = root / "lib.juno";
    const std::string mainSource =
        "program main;\n"
        "import \"lib.juno\";\n"
        "var value = 1;\n";
    {
        std::ofstream(mainPath) << mainSource;
        std::ofstream(libPath) << "program lib;\nvar imported = 2;\n";
    }

    JunoPL::FileSystemSource sources;
    JunoPL::ModuleLoader loader(sources);
    auto loadResult = loader.load(mainPath);
    REQUIRE(loadResult.root);
    REQUIRE(loadResult.files.size() == 2);
    REQUIRE(loadResult.imports.size() == 1);

    SemanticAnalyzer analyzer;
    analyzer.collect(*loadResult.root, loadResult.files);

    FeatureInput input;
    input.text = mainSource;
    input.documentPath = mainPath;
    input.fileId = 0;
    input.analyzer = &analyzer;
    input.files = &loadResult.files;
    input.imports = &loadResult.imports;

    const auto stringPos = locate(mainSource, "lib.juno");
    REQUIRE(stringPos.first == 1);
    input.line = stringPos.first;
    input.byteColumn = stringPos.second + 2;

    const auto definitions = JunoPL::Lsp::definitionAt(input);
    REQUIRE(definitions.size() == 1);
    CHECK(definitions[0].path == loadResult.files[1].path);
    CHECK(definitions[0].path.filename() == "lib.juno");
    CHECK(definitions[0].range.start.line == 0);
    CHECK(definitions[0].range.start.character == 0);
    CHECK(definitions[0].range.end.line == 0);
    CHECK(definitions[0].range.end.character == 0);

    // The import keyword itself is not the import string.
    input.byteColumn = 2;
    CHECK(JunoPL::Lsp::definitionAt(input).empty());

    std::filesystem::remove_all(root, ec);
}
