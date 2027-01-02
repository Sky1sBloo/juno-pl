module;

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

module junopl.lsp.symbols;

import junopl.common.location;
import junopl.diagnostics.sourcefile;
import junopl.lexer;
import junopl.lexer.tokens;
import junopl.lsp.position;
import junopl.moduleloader;
import junopl.parser.nodes;
import junopl.parser.nodes.expressions;
import junopl.parser.nodes.statements;

namespace JunoPL::Lsp {
namespace {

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

std::string join(const std::vector<std::string> &parts,
                 std::string_view separator) {
    std::string result;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            result += separator;
        }
        result += parts[i];
    }
    return result;
}

std::string parameterList(const std::vector<std::string> &parameters) {
    return "(" + join(parameters, ", ") + ")";
}

std::string declarationDetail(std::string_view keyword,
                              const std::string &name,
                              const std::vector<std::string> &parameters) {
    return std::format("{} {}{}", keyword, name, parameterList(parameters));
}

class DocumentContext {
  public:
    explicit DocumentContext(const FeatureInput &input) : mInput(input) {
        mFallbackLines = splitLines(input.text);

        Lexer lexer;
        auto lexOutput = lexer.tokenize(input.text, input.fileId);
        mTokens.reserve(lexOutput.tokens.size());
        for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
            mTokens.push_back(lexOutput.tokens.at(i));
        }
        const auto comments = lexOutput.tokens.comments();
        mComments.assign(comments.begin(), comments.end());
    }

    int fileId() const { return mInput.fileId; }

    const SourceLines &lines() const {
        if (mInput.files != nullptr && mInput.fileId >= 0 &&
            static_cast<std::size_t>(mInput.fileId) < mInput.files->size()) {
            const auto &sourceLines =
                (*mInput.files)[static_cast<std::size_t>(mInput.fileId)]
                    .sourceLines;
            if (!sourceLines.empty()) {
                return sourceLines;
            }
        }
        return mFallbackLines;
    }

    const std::vector<Token> &tokens() const { return mTokens; }
    const std::vector<Comment> &comments() const { return mComments; }

    Position startPosition(const SourceLocation &loc) const {
        const int line = std::max(0, loc.line);
        const int column = std::max(0, loc.colStart);
        return Position{line, byteColumnToUtf16(lines(), line, column)};
    }

    Position endPosition(const SourceLocation &loc) const {
        const int line = std::max(0, loc.line);
        const int start = std::max(0, loc.colStart);
        const int end = std::max(start, loc.colEnd);
        return Position{line, byteColumnToUtf16(lines(), line, end)};
    }

    Range rangeBetween(const SourceLocation &startLoc,
                       const SourceLocation &endLoc) const {
        return Range{startPosition(startLoc), endPosition(endLoc)};
    }

    Range sameLineRange(const SourceLocation &loc) const {
        return Range{startPosition(loc), endPosition(loc)};
    }

    SourceLocation lineEnd(const SourceLocation &start) const {
        const int line = std::max(0, start.line);
        const int startColumn = std::max(0, start.colStart);
        int endColumn = startColumn;
        const auto &sourceLines = lines();
        if (static_cast<std::size_t>(line) < sourceLines.size()) {
            endColumn = std::max(
                endColumn,
                static_cast<int>(
                    sourceLines[static_cast<std::size_t>(line)].size()));
        }
        return SourceLocation{line, startColumn, endColumn, start.fileId};
    }

    SourceLocation statementEnd(const SourceLocation &start) const {
        if (start.isValid()) {
            for (const Token &token : mTokens) {
                if (token.loc.fileId != start.fileId ||
                    token.type != TokenType::OP_SEMICOLON) {
                    continue;
                }
                if (token.loc.line > start.line ||
                    (token.loc.line == start.line &&
                     token.loc.colStart >= start.colStart)) {
                    return token.loc;
                }
            }
        }
        return lineEnd(start);
    }

    SourceLocation bodyEnd(const Body &body) const {
        if (body.endLoc.isValid()) {
            return body.endLoc;
        }
        if (body.loc.isValid()) {
            bool started = false;
            int depth = 0;
            for (const Token &token : mTokens) {
                if (token.loc.fileId != body.loc.fileId) {
                    continue;
                }
                if (!started) {
                    if (token.loc.line == body.loc.line &&
                        token.loc.colStart == body.loc.colStart &&
                        token.type == TokenType::OP_CBRAC_OP) {
                        started = true;
                        depth = 1;
                    }
                    continue;
                }
                if (token.type == TokenType::OP_CBRAC_OP) {
                    ++depth;
                } else if (token.type == TokenType::OP_CBRAC_CLO) {
                    --depth;
                    if (depth == 0) {
                        return token.loc;
                    }
                }
            }
        }

        const auto &sourceLines = lines();
        int lastLine =
            sourceLines.empty() ? 0 : static_cast<int>(sourceLines.size()) - 1;
        while (lastLine > 0 &&
               sourceLines[static_cast<std::size_t>(lastLine)].empty()) {
            --lastLine;
        }
        int endColumn = 0;
        if (static_cast<std::size_t>(lastLine) < sourceLines.size()) {
            endColumn = static_cast<int>(
                sourceLines[static_cast<std::size_t>(lastLine)].size());
        }
        return SourceLocation{lastLine, 0, endColumn, mInput.fileId};
    }

    int elseHeaderLine(const SourceLocation &braceLoc) const {
        if (!braceLoc.isValid()) {
            return 0;
        }
        int result = braceLoc.line;
        for (const Token &token : mTokens) {
            if (token.loc.fileId != braceLoc.fileId ||
                token.type != TokenType::K_ELSE) {
                continue;
            }
            if (token.loc.line < braceLoc.line ||
                (token.loc.line == braceLoc.line &&
                 token.loc.colStart <= braceLoc.colStart)) {
                result = token.loc.line;
            }
        }
        return result;
    }

  private:
    const FeatureInput &mInput;
    std::vector<std::string> mFallbackLines;
    std::vector<Token> mTokens;
    std::vector<Comment> mComments;
};

void appendBodySymbols(const Body &body,
                       std::vector<DocumentSymbolResult> &out,
                       const DocumentContext &ctx);
void collectStatementSymbols(const Statements &statement,
                             std::vector<DocumentSymbolResult> &out,
                             const DocumentContext &ctx);

DocumentSymbolResult makeVariableSymbol(const VarDeclaration &node,
                                        const DocumentContext &ctx) {
    DocumentSymbolResult result;
    result.name = node.identifier;
    result.detail = "var";
    result.kind = SymbolKind::Variable;
    result.range = ctx.rangeBetween(node.loc, ctx.statementEnd(node.loc));
    const SourceLocation selection =
        node.identifierLoc.isValid() ? node.identifierLoc : node.loc;
    result.selectionRange = ctx.sameLineRange(selection);
    return result;
}

DocumentSymbolResult makeListSymbol(const ListDeclaration &node,
                                    const DocumentContext &ctx) {
    DocumentSymbolResult result;
    result.name = node.identifier;
    result.detail = "list";
    result.kind = SymbolKind::Array;
    result.range = ctx.rangeBetween(node.loc, ctx.statementEnd(node.loc));
    const SourceLocation selection =
        node.identifierLoc.isValid() ? node.identifierLoc : node.loc;
    result.selectionRange = ctx.sameLineRange(selection);
    return result;
}

DocumentSymbolResult makeFunctionSymbol(const FunctionNode &node,
                                        const DocumentContext &ctx) {
    DocumentSymbolResult result;
    result.name = node.identifier;
    result.detail = declarationDetail("instr", node.identifier, node.params);
    result.kind = SymbolKind::Function;
    result.range = ctx.rangeBetween(node.loc, ctx.bodyEnd(node.body));
    const SourceLocation selection =
        node.identifierLoc.isValid() ? node.identifierLoc : node.loc;
    result.selectionRange = ctx.sameLineRange(selection);
    appendBodySymbols(node.body, result.children, ctx);
    return result;
}

DocumentSymbolResult makeExpressionSymbol(const CustomExpression &node,
                                          const DocumentContext &ctx) {
    DocumentSymbolResult result;
    result.name = node.identifier;
    result.detail = declarationDetail("expr", node.identifier, node.params);
    result.kind = SymbolKind::Function;
    result.range = ctx.rangeBetween(node.loc, ctx.statementEnd(node.loc));
    const SourceLocation selection =
        node.identifierLoc.isValid() ? node.identifierLoc : node.loc;
    result.selectionRange = ctx.sameLineRange(selection);
    return result;
}

DocumentSymbolResult makeEventSymbol(const EventNode &node,
                                     const DocumentContext &ctx) {
    DocumentSymbolResult result;
    result.name = node.identifier;
    result.detail = declarationDetail("on", node.identifier, node.params);
    result.kind = SymbolKind::Event;
    result.range = ctx.rangeBetween(node.loc, ctx.bodyEnd(node.body));
    const SourceLocation selection =
        node.identifierLoc.isValid() ? node.identifierLoc : node.loc;
    result.selectionRange = ctx.sameLineRange(selection);
    appendBodySymbols(node.body, result.children, ctx);
    return result;
}

DocumentSymbolResult makeReceiveSymbol(const ReceiveSocketNode &node,
                                       const DocumentContext &ctx) {
    DocumentSymbolResult result;
    result.name = "receive " + node.port;
    result.detail = std::format("receive {}{}", node.port,
                                parameterList(node.params));
    result.kind = SymbolKind::Event;
    result.range = ctx.rangeBetween(node.loc, ctx.bodyEnd(node.body));
    result.selectionRange = ctx.sameLineRange(node.loc);
    appendBodySymbols(node.body, result.children, ctx);
    return result;
}

void appendBodySymbols(const Body &body,
                       std::vector<DocumentSymbolResult> &out,
                       const DocumentContext &ctx) {
    for (const auto &statement : body.body) {
        if (statement != nullptr) {
            collectStatementSymbols(*statement, out, ctx);
        }
    }
}

void collectStatementSymbols(const Statements &statement,
                             std::vector<DocumentSymbolResult> &out,
                             const DocumentContext &ctx) {
    const auto &node = statement.statement;
    if (const auto *var = std::get_if<VarDeclaration>(&node)) {
        if (var->loc.fileId == ctx.fileId()) {
            out.push_back(makeVariableSymbol(*var, ctx));
        }
        return;
    }
    if (const auto *list = std::get_if<ListDeclaration>(&node)) {
        if (list->loc.fileId == ctx.fileId()) {
            out.push_back(makeListSymbol(*list, ctx));
        }
        return;
    }
    if (const auto *conditional = std::get_if<ConditionalStatement>(&node)) {
        appendBodySymbols(conditional->ifStatement.body, out, ctx);
        for (const auto &elif : conditional->elifStatements) {
            appendBodySymbols(elif.body, out, ctx);
        }
        if (conditional->elseStatement.loc.isValid()) {
            appendBodySymbols(conditional->elseStatement, out, ctx);
        }
        return;
    }
    if (const auto *repeat = std::get_if<RepeatLoop>(&node)) {
        appendBodySymbols(repeat->body, out, ctx);
        return;
    }
    if (const auto *whileLoop = std::get_if<WhileLoop>(&node)) {
        appendBodySymbols(whileLoop->body, out, ctx);
        return;
    }
    if (const auto *forLoop = std::get_if<ForLoop>(&node)) {
        appendBodySymbols(forLoop->body, out, ctx);
    }
}

void addFold(std::vector<FoldingRangeResult> &out, int startLine, int endLine,
             std::string_view kind) {
    if (startLine < 0 || endLine <= startLine) {
        return;
    }
    out.push_back(FoldingRangeResult{startLine, endLine, std::string(kind)});
}

void addBodyFold(const Body &body, int headerLine,
                 std::vector<FoldingRangeResult> &out,
                 const DocumentContext &ctx) {
    if (headerLine < 0) {
        return;
    }
    const SourceLocation end = ctx.bodyEnd(body);
    if (!end.isValid()) {
        return;
    }
    addFold(out, headerLine, end.line, "region");
}

void collectStatementFolds(const Statements &statement,
                           std::vector<FoldingRangeResult> &out,
                           const DocumentContext &ctx);
void collectBodyFolds(const Body &body, std::vector<FoldingRangeResult> &out,
                      const DocumentContext &ctx);

void collectStatementFolds(const Statements &statement,
                           std::vector<FoldingRangeResult> &out,
                           const DocumentContext &ctx) {
    const auto &node = statement.statement;
    if (const auto *conditional = std::get_if<ConditionalStatement>(&node)) {
        addBodyFold(conditional->ifStatement.body,
                    conditional->ifStatement.loc.line, out, ctx);
        collectBodyFolds(conditional->ifStatement.body, out, ctx);
        for (const auto &elif : conditional->elifStatements) {
            addBodyFold(elif.body, elif.loc.line, out, ctx);
            collectBodyFolds(elif.body, out, ctx);
        }
        if (conditional->elseStatement.loc.isValid()) {
            const int headerLine =
                ctx.elseHeaderLine(conditional->elseStatement.loc);
            addBodyFold(conditional->elseStatement, headerLine, out, ctx);
            collectBodyFolds(conditional->elseStatement, out, ctx);
        }
        return;
    }
    if (const auto *repeat = std::get_if<RepeatLoop>(&node)) {
        addBodyFold(repeat->body, repeat->loc.line, out, ctx);
        collectBodyFolds(repeat->body, out, ctx);
        return;
    }
    if (const auto *whileLoop = std::get_if<WhileLoop>(&node)) {
        addBodyFold(whileLoop->body, whileLoop->loc.line, out, ctx);
        collectBodyFolds(whileLoop->body, out, ctx);
        return;
    }
    if (const auto *forLoop = std::get_if<ForLoop>(&node)) {
        addBodyFold(forLoop->body, forLoop->loc.line, out, ctx);
        collectBodyFolds(forLoop->body, out, ctx);
    }
}

void collectBodyFolds(const Body &body, std::vector<FoldingRangeResult> &out,
                      const DocumentContext &ctx) {
    for (const auto &statement : body.body) {
        if (statement != nullptr) {
            collectStatementFolds(*statement, out, ctx);
        }
    }
}

void collectRootFolds(const RootNode &root,
                      std::vector<FoldingRangeResult> &out,
                      const DocumentContext &ctx) {
    for (const auto &node : root.body) {
        if (const auto *function = std::get_if<FunctionNode>(&node)) {
            if (function->loc.fileId != ctx.fileId()) {
                continue;
            }
            addBodyFold(function->body, function->loc.line, out, ctx);
            collectBodyFolds(function->body, out, ctx);
            continue;
        }
        if (const auto *event = std::get_if<EventNode>(&node)) {
            if (event->loc.fileId != ctx.fileId()) {
                continue;
            }
            addBodyFold(event->body, event->loc.line, out, ctx);
            collectBodyFolds(event->body, out, ctx);
            continue;
        }
        if (const auto *receive = std::get_if<ReceiveSocketNode>(&node)) {
            if (receive->loc.fileId != ctx.fileId()) {
                continue;
            }
            addBodyFold(receive->body, receive->loc.line, out, ctx);
            collectBodyFolds(receive->body, out, ctx);
        }
    }
}

void collectCommentFolds(const DocumentContext &ctx,
                         std::vector<FoldingRangeResult> &out) {
    bool inLineGroup = false;
    int groupStart = 0;
    int groupEnd = 0;

    auto flushLineGroup = [&]() {
        if (inLineGroup) {
            addFold(out, groupStart, groupEnd, "comment");
            inLineGroup = false;
        }
    };

    for (const Comment &comment : ctx.comments()) {
        if (comment.locRange.fileId != ctx.fileId()) {
            continue;
        }
        const int startLine = comment.locRange.start.line;
        const int endLine =
            std::max(startLine, comment.locRange.end.line);
        if (comment.kind == Comment::Kind::BLOCK) {
            flushLineGroup();
            addFold(out, startLine, endLine, "comment");
            continue;
        }

        if (inLineGroup && startLine == groupEnd + 1) {
            groupEnd = endLine;
        } else {
            flushLineGroup();
            inLineGroup = true;
            groupStart = startLine;
            groupEnd = endLine;
        }
    }
    flushLineGroup();
}

} // namespace

std::vector<DocumentSymbolResult> documentSymbols(const FeatureInput &input) {
    std::vector<DocumentSymbolResult> result;
    if (input.root == nullptr) {
        return result;
    }

    DocumentContext ctx(input);
    for (const auto &node : input.root->body) {
        if (const auto *var = std::get_if<VarDeclaration>(&node)) {
            if (var->loc.fileId == input.fileId) {
                result.push_back(makeVariableSymbol(*var, ctx));
            }
            continue;
        }
        if (const auto *list = std::get_if<ListDeclaration>(&node)) {
            if (list->loc.fileId == input.fileId) {
                result.push_back(makeListSymbol(*list, ctx));
            }
            continue;
        }
        if (const auto *function = std::get_if<FunctionNode>(&node)) {
            if (function->loc.fileId == input.fileId) {
                result.push_back(makeFunctionSymbol(*function, ctx));
            }
            continue;
        }
        if (const auto *expression = std::get_if<CustomExpression>(&node)) {
            if (expression->loc.fileId == input.fileId) {
                result.push_back(makeExpressionSymbol(*expression, ctx));
            }
            continue;
        }
        if (const auto *event = std::get_if<EventNode>(&node)) {
            if (event->loc.fileId == input.fileId) {
                result.push_back(makeEventSymbol(*event, ctx));
            }
            continue;
        }
        if (const auto *receive = std::get_if<ReceiveSocketNode>(&node)) {
            if (receive->loc.fileId == input.fileId) {
                result.push_back(makeReceiveSymbol(*receive, ctx));
            }
        }
    }
    return result;
}

std::vector<FoldingRangeResult> foldingRanges(const FeatureInput &input) {
    DocumentContext ctx(input);
    std::vector<FoldingRangeResult> result;
    if (input.root != nullptr) {
        collectRootFolds(*input.root, result, ctx);
    }
    collectCommentFolds(ctx, result);

    std::sort(result.begin(), result.end(),
              [](const FoldingRangeResult &a, const FoldingRangeResult &b) {
                  if (a.startLine != b.startLine) {
                      return a.startLine < b.startLine;
                  }
                  if (a.endLine != b.endLine) {
                      return a.endLine > b.endLine;
                  }
                  return a.kind < b.kind;
              });
    const auto newEnd = std::unique(
        result.begin(), result.end(),
        [](const FoldingRangeResult &a, const FoldingRangeResult &b) {
            return a.startLine == b.startLine && a.endLine == b.endLine &&
                   a.kind == b.kind;
        });
    result.erase(newEnd, result.end());
    return result;
}

} // namespace JunoPL::Lsp
