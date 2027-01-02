#include "doctest.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

import junopl.lexer;
import junopl.parser;
import junopl.semantic;
import junopl.lsp.completion;

namespace {
using JunoPL::Lsp::CompletionInput;
using JunoPL::Lsp::CompletionItem;
using JunoPL::SemanticAnalyzer;

std::vector<CompletionItem>
completeSource(const std::string &source, int line, int col,
               bool socketsMod = false,
               const std::filesystem::path &documentPath = {},
               const std::optional<std::filesystem::path> &workspaceRoot = {}) {
    JunoPL::Lexer lexer;
    auto lexOutput = lexer.tokenize(source, 0);
    JunoPL::Parser parser;
    auto parseOutput = parser.parse(lexOutput.tokens, 0);

    SemanticAnalyzer analyzer;
    if (parseOutput.root) {
        analyzer.collect(*parseOutput.root, socketsMod);
    }

    CompletionInput input;
    input.text = source;
    input.documentPath = documentPath;
    input.workspaceRoot = workspaceRoot;
    input.line = line;
    input.byteColumn = col;
    input.socketsMod = socketsMod;
    input.analyzer = &analyzer;
    input.fileId = 0;
    return JunoPL::Lsp::complete(input);
}

const CompletionItem *findItem(const std::vector<CompletionItem> &items,
                               const std::string &label) {
    for (const auto &item : items) {
        if (item.label == label) {
            return &item;
        }
    }
    return nullptr;
}

bool hasLabel(const std::vector<CompletionItem> &items,
              const std::string &label) {
    return findItem(items, label) != nullptr;
}

std::vector<std::string> labels(const std::vector<CompletionItem> &items) {
    std::vector<std::string> result;
    result.reserve(items.size());
    for (const auto &item : items) {
        result.push_back(item.label);
    }
    return result;
}
} // namespace

TEST_CASE("Completion - top level keywords and snippets") {
    const std::string source = "program test;\n";
    auto items = completeSource(source, 1, 0);
    for (const auto &label : {"program", "import", "var", "list", "on",
                              "instr", "expr", "receive"}) {
        INFO(label);
        const auto *item = findItem(items, label);
        REQUIRE(item != nullptr);
        CHECK(item->kind == JunoPL::Lsp::CompletionKind::Snippet);
        CHECK(item->isSnippet);
        CHECK_FALSE(item->detail.empty());
        CHECK_FALSE(item->documentation.empty());
    }
    const auto *on = findItem(items, "on");
    REQUIRE(on != nullptr);
    CHECK(on->insertText.find("on start() {") != std::string::npos);
    CHECK(on->insertText.find("$0") != std::string::npos);
    CHECK(on->replaceLine == 1);
    CHECK(on->replaceStartByte == 0);
    CHECK(on->replaceEndByte == 0);
}

TEST_CASE("Completion - statement keywords inside a body") {
    const std::string source =
        "program test;\non start() {\n  \n}\n";
    auto items = completeSource(source, 2, 2);
    for (const auto &label : {"if", "elif", "else", "for", "while", "repeat",
                              "break", "do", "emit", "var", "list"}) {
        INFO(label);
        CHECK(hasLabel(items, label));
    }
    CHECK_FALSE(hasLabel(items, "program"));
    CHECK_FALSE(hasLabel(items, "instr"));
    CHECK_FALSE(hasLabel(items, "from"));
    CHECK_FALSE(hasLabel(items, "to"));

    const auto *ifItem = findItem(items, "if");
    REQUIRE(ifItem != nullptr);
    CHECK(ifItem->insertText.find("if (") != std::string::npos);
    CHECK(ifItem->insertText.find('{') != std::string::npos);
    CHECK(ifItem->insertText.find("$0") != std::string::npos);

    const auto *forItem = findItem(items, "for");
    REQUIRE(forItem != nullptr);
    CHECK(forItem->insertText.find("from 0 to") != std::string::npos);
    CHECK(forItem->insertText.find("by 1") != std::string::npos);

    const auto *varItem = findItem(items, "var");
    REQUIRE(varItem != nullptr);
    CHECK(varItem->insertText.find("var ") != std::string::npos);
    CHECK(varItem->insertText.find("= 0;") != std::string::npos);
}

TEST_CASE("Completion - after do and do inline lists user instructions") {
    const std::string source =
        "program test;\ninstr greet(who) {\n}\non start() {\n  do \n  do inline \n}\n";
    auto items = completeSource(source, 4, 5);
    const auto *greet = findItem(items, "greet");
    REQUIRE(greet != nullptr);
    CHECK(greet->kind == JunoPL::Lsp::CompletionKind::Function);
    CHECK(greet->detail.find("instr greet") != std::string::npos);
    CHECK(greet->detail.find("who") != std::string::npos);

    auto inlineItems = completeSource(source, 5, 12);
    CHECK(hasLabel(inlineItems, "greet"));
}

TEST_CASE("Completion - qualified instruction functions") {
    const std::string source =
        "program test;\non start() {\n  do Game.\n}\n";
    auto items = completeSource(source, 2, 10);
    const auto *delay = findItem(items, "delay");
    REQUIRE(delay != nullptr);
    CHECK(delay->kind == JunoPL::Lsp::CompletionKind::Function);
    CHECK(delay->detail.find("Game.delay(seconds)") != std::string::npos);
    CHECK(delay->detail.find("seconds") != std::string::npos);
    CHECK(delay->documentation.find("Pauses") != std::string::npos);
    CHECK(delay->sortText.starts_with("04"));
    CHECK(hasLabel(items, "beep"));
    CHECK_FALSE(hasLabel(items, "frequencyOf"));
    CHECK(hasLabel(items, "localLog"));
}

TEST_CASE("Completion - qualified expression functions") {
    const std::string source =
        "program test;\non start() {\n  var x = Math.\n}\n";
    auto items = completeSource(source, 2, 16);
    const auto *absItem = findItem(items, "abs");
    REQUIRE(absItem != nullptr);
    CHECK(absItem->kind == JunoPL::Lsp::CompletionKind::Function);
    CHECK(absItem->detail.find("Math.abs") != std::string::npos);
    CHECK(hasLabel(items, "random"));
    CHECK_FALSE(hasLabel(items, "delay"));

    const std::string argSource =
        "program test;\non start() {\n  do Game.display(Math.)\n}\n";
    auto argItems = completeSource(argSource, 2, 23);
    CHECK(hasLabel(argItems, "abs"));
    CHECK_FALSE(hasLabel(argItems, "delay"));
}

TEST_CASE("Completion - socketsMod filters Socket qualifier") {
    const std::string source =
        "program test;\non start() {\n  do Socket.\n}\n";
    auto disabled = completeSource(source, 2, 12, false);
    CHECK(disabled.empty());
    auto enabled = completeSource(source, 2, 12, true);
    CHECK(hasLabel(enabled, "start"));
    CHECK(hasLabel(enabled, "send"));
    CHECK(hasLabel(enabled, "stop"));
}

TEST_CASE("Completion - expression symbols and tiers") {
    const std::string source =
        "program test;\n"
        "var top = 1;\n"
        "list items = [1];\n"
        "expr twice(x) x + x;\n"
        "instr helper() {\n"
        "}\n"
        "on start(param) {\n"
        "  var local = 1;\n"
        "  var use = \n"
        "}\n";
    auto items = completeSource(source, 8, 12);
    const auto *top = findItem(items, "top");
    REQUIRE(top != nullptr);
    CHECK(top->kind == JunoPL::Lsp::CompletionKind::Variable);
    CHECK(top->sortText.starts_with("02"));
    CHECK(hasLabel(items, "items"));
    const auto *local = findItem(items, "local");
    REQUIRE(local != nullptr);
    CHECK(local->sortText.starts_with("00"));
    const auto *param = findItem(items, "param");
    REQUIRE(param != nullptr);
    CHECK(param->sortText.starts_with("01"));
    const auto *twice = findItem(items, "twice");
    REQUIRE(twice != nullptr);
    CHECK(twice->kind == JunoPL::Lsp::CompletionKind::Function);
    CHECK(twice->detail.find("expr twice(x)") != std::string::npos);
    CHECK(twice->sortText.starts_with("03"));
    const auto *data = findItem(items, "data");
    REQUIRE(data != nullptr);
    CHECK(data->kind == JunoPL::Lsp::CompletionKind::Variable);
    const auto *trueItem = findItem(items, "true");
    REQUIRE(trueItem != nullptr);
    CHECK(trueItem->kind == JunoPL::Lsp::CompletionKind::Keyword);
    CHECK(trueItem->sortText.starts_with("05"));
    CHECK(hasLabel(items, "false"));
    CHECK_FALSE(hasLabel(items, "helper"));

    // Ordering: locals -> params -> top-level vars -> user functions ->
    // keywords.
    auto rank = [&](const std::string &label) {
        const auto *item = findItem(items, label);
        REQUIRE(item != nullptr);
        return item->sortText;
    };
    CHECK(rank("local") < rank("param"));
    CHECK(rank("param") < rank("top"));
    CHECK(rank("top") < rank("twice"));
    CHECK(rank("twice") < rank("true"));
}

TEST_CASE("Completion - events after on and emit") {
    const std::string source =
        "program test;\n"
        "on message(a) {\n"
        "}\n"
        "on \n"
        "on start() {\n"
        "  emit \n"
        "}\n";
    auto onItems = completeSource(source, 3, 3);
    const auto *start = findItem(onItems, "start");
    REQUIRE(start != nullptr);
    CHECK(start->kind == JunoPL::Lsp::CompletionKind::Event);
    CHECK(start->documentation.find("flight") != std::string::npos);
    const auto *message = findItem(onItems, "message");
    REQUIRE(message != nullptr);
    CHECK(message->detail.find("on message") != std::string::npos);
    CHECK(hasLabel(onItems, "update"));
    CHECK(hasLabel(onItems, "collision"));
    CHECK(hasLabel(onItems, "dock"));
    CHECK(hasLabel(onItems, "explode"));
    CHECK(hasLabel(onItems, "enterSOI"));

    auto emitItems = completeSource(source, 5, 7);
    CHECK(hasLabel(emitItems, "start"));
    CHECK(hasLabel(emitItems, "message"));
}

TEST_CASE("Completion - emit targets after to") {
    const std::string source =
        "program test;\n"
        "on message() {\n"
        "}\n"
        "on start() {\n"
        "  emit message() to \n"
        "}\n";
    auto items = completeSource(source, 4, 20);
    CHECK(hasLabel(items, "script"));
    CHECK(hasLabel(items, "craft"));
    CHECK(hasLabel(items, "nearby"));
    const auto *craft = findItem(items, "craft");
    REQUIRE(craft != nullptr);
    CHECK(craft->documentation.find("craft") != std::string::npos);
}

TEST_CASE("Completion - import workspace files as relative paths") {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "juno-completion-test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root / "sub", ec);
    {
        std::ofstream(root / "lib.juno") << "program lib;\n";
        std::ofstream(root / "sub" / "util.juno") << "program util;\n";
        std::ofstream(root / "main.juno") << "program main;\n";
    }

    const std::filesystem::path mainPath = root / "main.juno";
    const std::string source = "program main;\nimport \"\n";
    auto items = completeSource(source, 1, 8, false, mainPath, root);
    CHECK(hasLabel(items, "lib.juno"));
    CHECK(hasLabel(items, "sub/util.juno"));
    CHECK_FALSE(hasLabel(items, "main.juno"));
    const auto *lib = findItem(items, "lib.juno");
    REQUIRE(lib != nullptr);
    CHECK(lib->kind == JunoPL::Lsp::CompletionKind::File);
    CHECK(lib->insertText == "lib.juno");
    CHECK(lib->replaceLine == 1);
    CHECK(lib->replaceStartByte == 8);
    CHECK(lib->replaceEndByte == 8);

    const std::string prefixSource = "program main;\nimport \"li\n";
    auto prefixItems =
        completeSource(prefixSource, 1, 10, false, mainPath, root);
    CHECK(lib != nullptr);
    CHECK(hasLabel(prefixItems, "lib.juno"));
    CHECK_FALSE(hasLabel(prefixItems, "sub/util.juno"));
    const auto *prefixLib = findItem(prefixItems, "lib.juno");
    REQUIRE(prefixLib != nullptr);
    CHECK(prefixLib->replaceStartByte == 8);
    CHECK(prefixLib->replaceEndByte == 10);
    std::filesystem::remove_all(root, ec);
}

TEST_CASE("Completion - cursor in prefix replaces whole token") {
    // Cursor is inside the qualifier member name `delay`, not just at its end.
    const std::string qualifierSource =
        "program test;\non start() {\n  do Game.delay(1);\n}\n";
    const std::size_t delayPos = qualifierSource.find("delay");
    const std::size_t lineStart =
        qualifierSource.find("  do Game.delay(1);");
    const int delayColumn =
        static_cast<int>(delayPos - lineStart);
    auto items = completeSource(qualifierSource, 2, delayColumn + 3);
    const auto *delay = findItem(items, "delay");
    REQUIRE(delay != nullptr);
    CHECK(delay->replaceStartByte == delayColumn);
    CHECK(delay->replaceEndByte == delayColumn + 5);
    CHECK(delay->insertText == "delay");

    // Cursor in the middle of a statement keyword prefix replaces the whole
    // word with the snippet.
    const std::string partialSource =
        "program test;\non start() {\n  va x = 1;\n}\n";
    auto partialItems = completeSource(partialSource, 2, 4);
    const auto *varItem = findItem(partialItems, "var");
    REQUIRE(varItem != nullptr);
    CHECK(varItem->replaceStartByte == 2);
    CHECK(varItem->replaceEndByte == 4);
    CHECK(varItem->isSnippet);

    // Cursor in the middle of an in-scope variable name.
    const std::string variableSource =
        "program test;\nvar global = 1;\non start() {\n  var x = global;\n}\n";
    const std::size_t globalPos = variableSource.find("global;");
    const std::size_t globalLineStart =
        variableSource.rfind('\n', globalPos) + 1;
    const int globalColumn = static_cast<int>(globalPos - globalLineStart);
    auto variableItems =
        completeSource(variableSource, 3, globalColumn + 3);
    const auto *global = findItem(variableItems, "global");
    REQUIRE(global != nullptr);
    CHECK(global->replaceStartByte == globalColumn);
    CHECK(global->replaceEndByte == globalColumn + 6);
    CHECK(global->insertText == "global");
}
