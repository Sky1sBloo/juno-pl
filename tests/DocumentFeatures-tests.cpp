#include "doctest.h"
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

import junopl.diagnostics.sourcefile;
import junopl.lexer;
import junopl.lsp.symbols;
import junopl.parser;
import junopl.parser.nodes;

namespace {

using JunoPL::Lsp::DocumentSymbolResult;
using JunoPL::Lsp::FeatureInput;
using JunoPL::Lsp::FoldingRangeResult;
using JunoPL::Lsp::SymbolKind;
using JunoPL::RootNode;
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
    std::unique_ptr<RootNode> root;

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
        root = std::move(parseOutput.root);
    }

    FeatureInput input() const {
        FeatureInput input;
        input.text = source;
        input.documentPath = "test.juno";
        input.fileId = fileId;
        input.files = &files;
        input.root = root.get();
        return input;
    }
};

std::string representativeSource() {
    return "program test;\n"                              // 0
           "var counter = 0;\n"                           // 1
           "list names = [\"a\", \"b\"];\n"               // 2
           "/// Greets someone.\n"                        // 3
           "instr greet(who, times) {\n"                 // 4
           "  var message = \"héllo\";\n"                 // 5
           "  if (times > 0) {\n"                        // 6
           "    var local = 1;\n"                        // 7
           "  } else {\n"                                // 8
           "    list fallback = [\"x\"];\n"              // 9
           "  }\n"                                       // 10
           "  for i from 0 to times by 1 {\n"            // 11
           "    var loopVar = i;\n"                      // 12
           "  }\n"                                       // 13
           "}\n"                                         // 14
           "/* block\n"                                  // 15
           "   comment */\n"                             // 16
           "expr twice(value) value + value;\n"          // 17
           "on start(param) {\n"                         // 18
           "  // line one\n"                             // 19
           "  // line two\n"                             // 20
           "  var local = param;\n"                      // 21
           "}\n"                                         // 22
           "receive 3000(data) {\n"                      // 23
           "  var incoming = data;\n"                    // 24
           "}\n"                                         // 25
           "var unicode = \"hé😀\";\n";                  // 26
}

bool hasFold(const std::vector<FoldingRangeResult> &ranges, int startLine,
             int endLine, std::string_view kind) {
    for (const auto &range : ranges) {
        if (range.startLine == startLine && range.endLine == endLine &&
            range.kind == kind) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST_CASE("DocumentSymbols - representative declarations and nested items") {
    ParsedSource parsed(representativeSource());
    const auto symbols = JunoPL::Lsp::documentSymbols(parsed.input());
    REQUIRE(symbols.size() == 7);

    // Top-level var.
    CHECK(symbols[0].name == "counter");
    CHECK(static_cast<int>(symbols[0].kind) ==
          static_cast<int>(SymbolKind::Variable));
    CHECK(symbols[0].detail == "var");
    CHECK(symbols[0].range.start.line == 1);
    CHECK(symbols[0].range.start.character == 0);
    CHECK(symbols[0].range.end.line == 1);
    CHECK(symbols[0].range.end.character == 16);
    CHECK(symbols[0].selectionRange.start.line == 1);
    CHECK(symbols[0].selectionRange.start.character == 4);
    CHECK(symbols[0].selectionRange.end.character == 11);
    CHECK(symbols[0].children.empty());

    // Top-level list.
    CHECK(symbols[1].name == "names");
    CHECK(static_cast<int>(symbols[1].kind) ==
          static_cast<int>(SymbolKind::Array));
    CHECK(symbols[1].detail == "list");
    CHECK(symbols[1].range.end.line == 2);
    CHECK(symbols[1].range.end.character == 24);
    CHECK(symbols[1].selectionRange.start.character == 5);
    CHECK(symbols[1].selectionRange.end.character == 10);

    // Instruction with nested var/list declarations in if/else and for bodies.
    const auto &greet = symbols[2];
    CHECK(greet.name == "greet");
    CHECK(static_cast<int>(greet.kind) ==
          static_cast<int>(SymbolKind::Function));
    CHECK(greet.detail == "instr greet(who, times)");
    CHECK(greet.range.start.line == 4);
    CHECK(greet.range.start.character == 0);
    CHECK(greet.range.end.line == 14);
    CHECK(greet.range.end.character == 1);
    CHECK(greet.selectionRange.start.line == 4);
    CHECK(greet.selectionRange.start.character == 6);
    CHECK(greet.selectionRange.end.character == 11);
    REQUIRE(greet.children.size() == 4);

    CHECK(greet.children[0].name == "message");
    CHECK(static_cast<int>(greet.children[0].kind) ==
          static_cast<int>(SymbolKind::Variable));
    CHECK(greet.children[0].range.start.line == 5);
    CHECK(greet.children[0].range.start.character == 2);
    // UTF-16 columns: "é" is one UTF-16 code unit but two UTF-8 bytes.
    CHECK(greet.children[0].range.end.line == 5);
    CHECK(greet.children[0].range.end.character == 24);
    CHECK(greet.children[0].selectionRange.start.character == 6);
    CHECK(greet.children[0].selectionRange.end.character == 13);

    CHECK(greet.children[1].name == "local");
    CHECK(static_cast<int>(greet.children[1].kind) ==
          static_cast<int>(SymbolKind::Variable));
    CHECK(greet.children[1].range.start.line == 7);
    CHECK(greet.children[1].range.end.line == 7);
    CHECK(greet.children[1].range.end.character == 18);

    CHECK(greet.children[2].name == "fallback");
    CHECK(static_cast<int>(greet.children[2].kind) ==
          static_cast<int>(SymbolKind::Array));
    CHECK(greet.children[2].range.start.line == 9);
    CHECK(greet.children[2].range.end.line == 9);
    CHECK(greet.children[2].range.end.character == 26);

    CHECK(greet.children[3].name == "loopVar");
    CHECK(greet.children[3].range.start.line == 12);
    CHECK(greet.children[3].range.end.character == 20);

    // Custom expression.
    const auto &twice = symbols[3];
    CHECK(twice.name == "twice");
    CHECK(static_cast<int>(twice.kind) ==
          static_cast<int>(SymbolKind::Function));
    CHECK(twice.detail == "expr twice(value)");
    CHECK(twice.range.start.line == 17);
    CHECK(twice.range.end.line == 17);
    CHECK(twice.range.end.character == 32);
    CHECK(twice.selectionRange.start.character == 5);
    CHECK(twice.selectionRange.end.character == 10);
    CHECK(twice.children.empty());

    // Event with a local variable.
    const auto &start = symbols[4];
    CHECK(start.name == "start");
    CHECK(static_cast<int>(start.kind) ==
          static_cast<int>(SymbolKind::Event));
    CHECK(start.detail == "on start(param)");
    CHECK(start.range.start.line == 18);
    CHECK(start.range.end.line == 22);
    CHECK(start.range.end.character == 1);
    CHECK(start.selectionRange.start.character == 3);
    CHECK(start.selectionRange.end.character == 8);
    REQUIRE(start.children.size() == 1);
    CHECK(start.children[0].name == "local");
    CHECK(start.children[0].range.start.line == 21);
    CHECK(start.children[0].range.end.character == 20);

    // Receive socket declaration.
    const auto &receive = symbols[5];
    CHECK(receive.name == "receive 3000");
    CHECK(static_cast<int>(receive.kind) ==
          static_cast<int>(SymbolKind::Event));
    CHECK(receive.detail == "receive 3000(data)");
    CHECK(receive.range.start.line == 23);
    CHECK(receive.range.end.line == 25);
    CHECK(receive.range.end.character == 1);
    CHECK(receive.selectionRange.start.character == 0);
    CHECK(receive.selectionRange.end.character == 7);
    REQUIRE(receive.children.size() == 1);
    CHECK(receive.children[0].name == "incoming");
    CHECK(receive.children[0].range.start.line == 24);
    CHECK(receive.children[0].range.end.character == 22);

    // UTF-16 range end for a line containing a surrogate pair (emoji).
    const auto &unicode = symbols[6];
    CHECK(unicode.name == "unicode");
    CHECK(unicode.range.start.line == 26);
    CHECK(unicode.range.end.line == 26);
    CHECK(unicode.range.end.character == 21);
    CHECK(unicode.selectionRange.start.character == 4);
    CHECK(unicode.selectionRange.end.character == 11);
}

TEST_CASE("DocumentSymbols - empty without an AST") {
    FeatureInput input;
    input.text = "program test;\nvar x = 1;\n";
    input.root = nullptr;
    CHECK(JunoPL::Lsp::documentSymbols(input).empty());
}

TEST_CASE("FoldingRanges - bodies, control-flow blocks, and comments") {
    ParsedSource parsed(representativeSource());
    const auto ranges = JunoPL::Lsp::foldingRanges(parsed.input());
    REQUIRE(ranges.size() == 8);

    CHECK(ranges[0].startLine == 4);
    CHECK(ranges[0].endLine == 14);
    CHECK(ranges[0].kind == "region");

    CHECK(ranges[1].startLine == 6);
    CHECK(ranges[1].endLine == 8);
    CHECK(ranges[1].kind == "region");

    CHECK(ranges[2].startLine == 8);
    CHECK(ranges[2].endLine == 10);
    CHECK(ranges[2].kind == "region");

    CHECK(ranges[3].startLine == 11);
    CHECK(ranges[3].endLine == 13);
    CHECK(ranges[3].kind == "region");

    CHECK(ranges[4].startLine == 15);
    CHECK(ranges[4].endLine == 16);
    CHECK(ranges[4].kind == "comment");

    CHECK(ranges[5].startLine == 18);
    CHECK(ranges[5].endLine == 22);
    CHECK(ranges[5].kind == "region");

    CHECK(ranges[6].startLine == 19);
    CHECK(ranges[6].endLine == 20);
    CHECK(ranges[6].kind == "comment");

    CHECK(ranges[7].startLine == 23);
    CHECK(ranges[7].endLine == 25);
    CHECK(ranges[7].kind == "region");
}

TEST_CASE("FoldingRanges - elif, while, and repeat blocks") {
    const std::string source =
        "program test;\n"                       // 0
        "instr loops() {\n"                     // 1
        "  if (true) {\n"                       // 2
        "    var a = 1;\n"                      // 3
        "  } elif (false) {\n"                  // 4
        "    var b = 2;\n"                      // 5
        "  } else {\n"                          // 6
        "    var c = 3;\n"                      // 7
        "  }\n"                                 // 8
        "  while (true) {\n"                    // 9
        "    break;\n"                          // 10
        "  }\n"                                 // 11
        "  repeat 2 {\n"                        // 12
        "    break;\n"                          // 13
        "  }\n"                                 // 14
        "}\n";                                  // 15
    ParsedSource parsed(source);
    const auto ranges = JunoPL::Lsp::foldingRanges(parsed.input());

    CHECK(hasFold(ranges, 1, 15, "region"));
    CHECK(hasFold(ranges, 2, 4, "region"));
    CHECK(hasFold(ranges, 4, 6, "region"));
    CHECK(hasFold(ranges, 6, 8, "region"));
    CHECK(hasFold(ranges, 9, 11, "region"));
    CHECK(hasFold(ranges, 12, 14, "region"));
}

TEST_CASE("FoldingRanges - single-line comments and blocks do not fold") {
    const std::string source =
        "program test;\n"        // 0
        "var a = 1; // one\n"    // 1
        "/* single line */\n"    // 2
        "var b = 2;\n";          // 3
    ParsedSource parsed(source);
    const auto ranges = JunoPL::Lsp::foldingRanges(parsed.input());
    CHECK(ranges.empty());
}
