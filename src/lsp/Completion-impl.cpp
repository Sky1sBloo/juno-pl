module;

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

module junopl.lsp.completion;

import junopl.common.path;
import junopl.diagnostics.sourcefile;
import junopl.lexer;
import junopl.lexer.tokens;
import junopl.metadata;
import junopl.semantic;
import junopl.stl;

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
        const std::size_t stop = end == std::string_view::npos ? text.size() : end;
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

bool isWordStart(char ch) {
    return std::isalpha(static_cast<unsigned char>(ch)) != 0 || ch == '_';
}

bool isWordChar(char ch) {
    return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_';
}

bool isWordToken(const Token &token) {
    if (token.value.empty() || !isWordStart(token.value.front())) {
        return false;
    }
    return std::all_of(token.value.begin(), token.value.end(),
                       [](char ch) { return isWordChar(ch); });
}

bool startsWith(std::string_view value, std::string_view prefix) {
    return value.size() >= prefix.size() &&
           value.substr(0, prefix.size()) == prefix;
}

bool startsWithCaseInsensitive(std::string_view value, std::string_view prefix) {
    if (value.size() < prefix.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        const auto a = static_cast<unsigned char>(value[i]);
        const auto b = static_cast<unsigned char>(prefix[i]);
        if (std::tolower(a) != std::tolower(b)) {
            return false;
        }
    }
    return true;
}

std::string sortKey(int tier, const std::string &label) {
    return std::format("{:02d}_{}", tier, label);
}

void sortItems(std::vector<CompletionItem> &items) {
    std::stable_sort(items.begin(), items.end(),
                     [](const CompletionItem &a, const CompletionItem &b) {
                         if (a.sortText != b.sortText) {
                             return a.sortText < b.sortText;
                         }
                         return a.label < b.label;
                     });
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

std::string effectSignature(const Signature &signature) {
    std::vector<std::string> params;
    params.reserve(signature.parameters.size() + (signature.variadic ? 1 : 0));
    for (std::size_t i = 0; i < signature.parameters.size(); ++i) {
        const auto &param = signature.parameters[i];
        if (!param.name.empty()) {
            params.push_back(param.name);
        } else {
            params.push_back(std::format("arg{}", i + 1));
        }
    }
    if (signature.variadic) {
        params.emplace_back("...");
    }
    return join(params, ", ");
}

std::string functionDetail(const std::string &qualifier,
                           const FunctionInfo &function) {
    std::vector<std::string> signatures;
    for (const auto &signature : function.signatures) {
        signatures.push_back(std::format(
            "{}.{}({})", qualifier, function.identifier,
            effectSignature(signature)));
    }
    if (signatures.empty()) {
        return std::format("{}.{}", qualifier, function.identifier);
    }
    return join(signatures, " or ");
}

std::optional<KeywordInfo> keywordInfo(Keyword id) {
    for (const auto &info : keywords()) {
        if (info.id == id) {
            return info;
        }
    }
    return std::nullopt;
}

std::string keywordSnippet(Keyword id) {
    switch (id) {
    case Keyword::PROGRAM:
        return "program ${1:name};$0";
    case Keyword::IMPORT:
        return "import \"${1:path}\";$0";
    case Keyword::VAR:
        return "var ${1:name} = 0;$0";
    case Keyword::LIST:
        return "list ${1:name} = [${2:0}];$0";
    case Keyword::ON:
        return "on start() {\n\t$0\n}";
    case Keyword::INSTR:
        return "instr ${1:name}(${2}) {\n\t$0\n}";
    case Keyword::EXPR:
        return "expr ${1:name}(${2}) ${3:0};$0";
    case Keyword::RECEIVE:
        return "receive ${1:port}(${2}) {\n\t$0\n}";
    case Keyword::IF:
        return "if (${1:condition}) {\n\t$0\n}";
    case Keyword::ELIF:
        return "elif (${1:condition}) {\n\t$0\n}";
    case Keyword::ELSE:
        return "else {\n\t$0\n}";
    case Keyword::FOR:
        return "for ${1:i} from 0 to ${2:10} by 1 {\n\t$0\n}";
    case Keyword::WHILE:
        return "while (${1:condition}) {\n\t$0\n}";
    case Keyword::REPEAT:
        return "repeat ${1:5} {\n\t$0\n}";
    case Keyword::BREAK:
        return "break;$0";
    case Keyword::DO:
        return "do ${1:instruction}(${2});$0";
    case Keyword::EMIT:
        return "emit ${1:event}(${2}) to ${3:script};$0";
    default:
        return {};
    }
}

CompletionItem keywordItem(const KeywordInfo &info, int tier) {
    CompletionItem item;
    item.label = std::string(info.text);
    item.kind = CompletionKind::Snippet;
    item.detail = "snippet";
    item.documentation = std::string(info.docs);
    item.insertText = keywordSnippet(info.id);
    item.isSnippet = true;
    item.sortText = sortKey(tier, item.label);
    return item;
}

std::string symbolDetail(const Symbol &symbol) {
    switch (symbol.kind) {
    case Symbol::Kind::Variable:
        return std::format("var {}", symbol.name);
    case Symbol::Kind::List:
        return std::format("list {}", symbol.name);
    case Symbol::Kind::Parameter:
        return std::format("param {}", symbol.name);
    case Symbol::Kind::Instruction:
        return std::format("instr {}{}", symbol.name,
                           parameterList(symbol.parameters));
    case Symbol::Kind::Expression:
        return std::format("expr {}{}", symbol.name,
                           parameterList(symbol.parameters));
    case Symbol::Kind::Event:
        return std::format("on {}{}", symbol.name,
                           parameterList(symbol.parameters));
    }
    return symbol.name;
}

CompletionKind symbolCompletionKind(Symbol::Kind kind) {
    switch (kind) {
    case Symbol::Kind::Instruction:
    case Symbol::Kind::Expression:
        return CompletionKind::Function;
    case Symbol::Kind::Event:
        return CompletionKind::Event;
    default:
        return CompletionKind::Variable;
    }
}

bool sameDeclaration(const Symbol &a, const Symbol &b) {
    return a.kind == b.kind && a.declaredAt.fileId == b.declaredAt.fileId &&
           a.declaredAt.line == b.declaredAt.line &&
           a.declaredAt.colStart == b.declaredAt.colStart;
}

bool isGlobalSymbol(const Symbol &symbol,
                    const std::unordered_map<std::string, Symbol> &globals,
                    const std::string &name) {
    const auto found = globals.find(name);
    return found != globals.end() && sameDeclaration(found->second, symbol);
}

CompletionItem symbolItem(const Symbol &symbol, int tier, int line,
                          int replaceStart, int replaceEnd) {
    CompletionItem item;
    item.label = symbol.name;
    item.kind = symbolCompletionKind(symbol.kind);
    item.detail = symbolDetail(symbol);
    item.documentation = symbol.docs;
    item.insertText = symbol.name;
    item.isSnippet = false;
    item.sortText = sortKey(tier, item.label);
    item.replaceLine = line;
    item.replaceStartByte = replaceStart;
    item.replaceEndByte = replaceEnd;
    return item;
}

struct CursorContext {
    int line = 0;
    int cursorCol = 0;
    int replaceStart = 0;
    int replaceEnd = 0;
    std::string prefix;
    std::vector<Token> tokens;
    std::vector<Token> prior;
    std::vector<Token> statement;
    int braceDepth = 0;
    int parenDepth = 0;
    int bracketDepth = 0;
    bool hasQualifier = false;
    std::string qualifier;
    bool qualifierAtInstruction = false;
};

CursorContext analyzeCursor(const std::string &text, int fileId, int line,
                            int byteColumn) {
    CursorContext context;
    context.line = line;
    const auto lines = splitLines(text);
    if (line < 0 || static_cast<std::size_t>(line) >= lines.size()) {
        context.cursorCol = 0;
        return context;
    }
    const std::string &lineText = lines[static_cast<std::size_t>(line)];
    const int cursorCol = std::clamp(
        byteColumn, 0, static_cast<int>(lineText.size()));
    context.cursorCol = cursorCol;
    context.replaceStart = cursorCol;
    context.replaceEnd = cursorCol;

    Lexer lexer;
    auto lexOutput = lexer.tokenize(text, fileId);
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        context.tokens.push_back(lexOutput.tokens.at(i));
    }

    int currentWordIndex = -1;
    for (std::size_t i = 0; i < context.tokens.size(); ++i) {
        const Token &token = context.tokens[i];
        if (!isWordToken(token) || token.loc.line != line) {
            continue;
        }
        if (token.loc.colStart < cursorCol && cursorCol <= token.loc.colEnd) {
            currentWordIndex = static_cast<int>(i);
            context.replaceStart = token.loc.colStart;
            context.replaceEnd = token.loc.colEnd;
            const int start = std::max(0, token.loc.colStart);
            const int length = std::max(0, cursorCol - start);
            context.prefix = lineText.substr(
                static_cast<std::size_t>(start),
                std::min<std::size_t>(static_cast<std::size_t>(length),
                                      lineText.size() -
                                          static_cast<std::size_t>(start)));
            break;
        }
    }

    for (std::size_t i = 0; i < context.tokens.size(); ++i) {
        if (static_cast<int>(i) == currentWordIndex) {
            continue;
        }
        const Token &token = context.tokens[i];
        if (token.loc.line < line ||
            (token.loc.line == line && token.loc.colEnd <= cursorCol)) {
            context.prior.push_back(token);
        }
    }

    for (const Token &token : context.prior) {
        if (token.type == TokenType::OP_CBRAC_OP) {
            ++context.braceDepth;
        } else if (token.type == TokenType::OP_CBRAC_CLO) {
            if (context.braceDepth > 0) {
                --context.braceDepth;
            }
        }
    }

    std::size_t statementStart = 0;
    for (std::size_t i = 0; i < context.prior.size(); ++i) {
        const TokenType type = context.prior[i].type;
        if (type == TokenType::OP_SEMICOLON ||
            type == TokenType::OP_CBRAC_OP ||
            type == TokenType::OP_CBRAC_CLO) {
            statementStart = i + 1;
        }
    }
    for (std::size_t i = statementStart; i < context.prior.size(); ++i) {
        context.statement.push_back(context.prior[i]);
        const TokenType type = context.prior[i].type;
        if (type == TokenType::OP_PAR_OP) {
            ++context.parenDepth;
        } else if (type == TokenType::OP_PAR_CLO && context.parenDepth > 0) {
            --context.parenDepth;
        } else if (type == TokenType::OP_BRAC_OP) {
            ++context.bracketDepth;
        } else if (type == TokenType::OP_BRAC_CLO && context.bracketDepth > 0) {
            --context.bracketDepth;
        }
    }

    if (!context.prior.empty() && context.prior.back().type == TokenType::OP_DOT) {
        const auto dotIndex = context.prior.size() - 1;
        if (dotIndex > 0) {
            const Token &qualifierToken = context.prior[dotIndex - 1];
            if (isWordToken(qualifierToken)) {
                context.hasQualifier = true;
                context.qualifier = qualifierToken.value;
                int depth = 0;
                for (std::size_t i = statementStart; i < dotIndex - 1; ++i) {
                    const TokenType type = context.prior[i].type;
                    if (type == TokenType::OP_PAR_OP) {
                        ++depth;
                    } else if (type == TokenType::OP_PAR_CLO && depth > 0) {
                        --depth;
                    }
                }
                const bool startsWithDo =
                    !context.statement.empty() &&
                    context.statement.front().type == TokenType::K_DO;
                context.qualifierAtInstruction = startsWithDo && depth == 0;
            }
        }
    }

    return context;
}

bool insideEventHandler(const std::vector<Token> &prior) {
    std::vector<bool> handlerStack;
    bool headerIsHandler = false;
    bool hasHeaderToken = false;
    for (const Token &token : prior) {
        if (token.type == TokenType::OP_CBRAC_OP) {
            handlerStack.push_back(headerIsHandler);
            hasHeaderToken = false;
            headerIsHandler = false;
            continue;
        }
        if (token.type == TokenType::OP_CBRAC_CLO) {
            if (!handlerStack.empty()) {
                handlerStack.pop_back();
            }
            hasHeaderToken = false;
            headerIsHandler = false;
            continue;
        }
        if (token.type == TokenType::OP_SEMICOLON) {
            hasHeaderToken = false;
            headerIsHandler = false;
            continue;
        }
        if (!hasHeaderToken) {
            hasHeaderToken = true;
            headerIsHandler = token.type == TokenType::K_ON ||
                              token.type == TokenType::K_RECEIVE;
        }
    }
    return std::any_of(handlerStack.begin(), handlerStack.end(),
                       [](bool value) { return value; });
}

bool isImportStringContext(const CursorContext &context,
                           const std::string &text, const std::string &lineText,
                           std::string &prefix, int &replaceStart,
                           int &replaceEnd) {
    (void)text;
    for (std::size_t i = 0; i < context.statement.size(); ++i) {
        if (context.statement[i].type == TokenType::K_IMPORT) {
            const int importEnd = context.statement[i].loc.colEnd;
            if (context.line != context.statement[i].loc.line) {
                return false;
            }
            int openQuote = -1;
            for (int col = std::max(0, importEnd);
                 col < context.cursorCol && col < static_cast<int>(lineText.size());
                 ++col) {
                if (lineText[static_cast<std::size_t>(col)] == '"') {
                    openQuote = col;
                    break;
                }
            }
            if (openQuote < 0) {
                return false;
            }
            int closeQuote = -1;
            for (int col = openQuote + 1;
                 col < static_cast<int>(lineText.size()); ++col) {
                if (lineText[static_cast<std::size_t>(col)] == '"' &&
                    (col == openQuote + 1 ||
                     lineText[static_cast<std::size_t>(col - 1)] != '\\')) {
                    closeQuote = col;
                    break;
                }
            }
            if (closeQuote >= 0 && context.cursorCol > closeQuote) {
                return false;
            }
            const int end = closeQuote >= 0 ? closeQuote : context.cursorCol;
            const int start = openQuote + 1;
            prefix = lineText.substr(
                static_cast<std::size_t>(start),
                static_cast<std::size_t>(
                    std::max(0, context.cursorCol - start)));
            replaceStart = start;
            replaceEnd = end;
            return true;
        }
        if (context.statement[i].type == TokenType::OP_SEMICOLON) {
            break;
        }
    }
    return false;
}

bool isExpressionContext(const CursorContext &context) {
    if (context.statement.empty()) {
        return false;
    }
    const Token &first = context.statement.front();
    const Token &last = context.statement.back();

    const bool declarationHeader =
        first.type == TokenType::K_ON || first.type == TokenType::K_INSTR ||
        first.type == TokenType::K_RECEIVE || first.type == TokenType::K_EXPR;
    if (declarationHeader && context.parenDepth > 0) {
        return false;
    }
    if (first.type == TokenType::K_EXPR &&
        last.type == TokenType::OP_PAR_CLO && context.parenDepth == 0) {
        return true;
    }

    switch (last.type) {
    case TokenType::OP_EQUAL:
    case TokenType::OP_PLUS_EQUAL:
    case TokenType::OP_MINUS_EQUAL:
    case TokenType::OP_MULT_EQUAL:
    case TokenType::OP_DIVIDE_EQUAL:
    case TokenType::OP_PLUS:
    case TokenType::OP_MINUS:
    case TokenType::OP_MULT:
    case TokenType::OP_DIVIDE:
    case TokenType::OP_MOD:
    case TokenType::OP_COMP_EQ:
    case TokenType::OP_COMP_NOT_EQ:
    case TokenType::OP_COMP_GREATER:
    case TokenType::OP_COMP_LESS:
    case TokenType::OP_COMP_GREATER_EQ:
    case TokenType::OP_COMP_LESS_EQ:
    case TokenType::K_AND:
    case TokenType::K_OR:
    case TokenType::K_NOT:
    case TokenType::OP_PAR_OP:
    case TokenType::OP_COMMA:
    case TokenType::OP_BRAC_OP:
    case TokenType::OP_QUESTION:
    case TokenType::K_IF:
    case TokenType::K_ELIF:
    case TokenType::K_WHILE:
    case TokenType::K_REPEAT:
    case TokenType::K_FROM:
    case TokenType::K_TO:
    case TokenType::K_BY:
        return true;
    default:
        return false;
    }
}

std::vector<CompletionItem> topLevelItems(const std::string &prefix, int line,
                                          int replaceStart, int replaceEnd) {
    std::vector<CompletionItem> items;
    for (const auto &info : keywordsIn(KeywordCategory::TOP_LEVEL)) {
        if (!startsWithCaseInsensitive(info.text, prefix)) {
            continue;
        }
        auto item = keywordItem(info, 5);
        item.replaceLine = line;
        item.replaceStartByte = replaceStart;
        item.replaceEndByte = replaceEnd;
        items.push_back(std::move(item));
    }
    return items;
}

std::vector<CompletionItem> statementItems(const std::string &prefix, int line,
                                           int replaceStart, int replaceEnd) {
    static const std::vector<Keyword> bodyKeywords = {
        Keyword::IF,    Keyword::ELIF, Keyword::ELSE, Keyword::FOR,
        Keyword::WHILE, Keyword::REPEAT, Keyword::BREAK, Keyword::DO,
        Keyword::EMIT,  Keyword::VAR,  Keyword::LIST,
    };
    std::vector<CompletionItem> items;
    for (Keyword keyword : bodyKeywords) {
        const auto info = keywordInfo(keyword);
        if (!info.has_value() ||
            !startsWithCaseInsensitive(info->text, prefix)) {
            continue;
        }
        auto item = keywordItem(*info, 5);
        item.replaceLine = line;
        item.replaceStartByte = replaceStart;
        item.replaceEndByte = replaceEnd;
        items.push_back(std::move(item));
    }
    return items;
}

std::vector<CompletionItem> eventItems(const CursorContext &context,
                                       const std::string &prefix,
                                       const SemanticAnalyzer *analyzer) {
    std::vector<CompletionItem> items;
    std::unordered_set<std::string> seen;

    auto addEvent = [&](const std::string &name, const std::string &detail,
                        const std::string &docs, int tier) {
        if (!startsWithCaseInsensitive(name, prefix) ||
            !seen.insert(name).second) {
            return;
        }
        CompletionItem item;
        item.label = name;
        item.kind = CompletionKind::Event;
        item.detail = detail;
        item.documentation = docs;
        item.insertText = name;
        item.sortText = sortKey(tier, name);
        item.replaceLine = context.line;
        item.replaceStartByte = context.replaceStart;
        item.replaceEndByte = context.replaceEnd;
        items.push_back(std::move(item));
    };

    for (const auto &event : events()) {
        addEvent(std::string(event.junoName),
                 std::format("on {}()", event.junoName),
                 std::string(event.docs), 5);
    }
    if (analyzer != nullptr && !analyzer->scopes().empty()) {
        for (const auto &[name, symbol] :
             analyzer->scopes().front().symbols) {
            if (symbol.kind != Symbol::Kind::Event) {
                continue;
            }
            addEvent(name, symbolDetail(symbol), symbol.docs, 3);
        }
    }
    return items;
}

std::vector<CompletionItem> emitTargetItems(const CursorContext &context,
                                            const std::string &prefix) {
    std::vector<CompletionItem> items;
    for (const auto &target : emitTargets()) {
        if (!startsWithCaseInsensitive(target.name, prefix)) {
            continue;
        }
        CompletionItem item;
        item.label = std::string(target.name);
        item.kind = CompletionKind::Keyword;
        item.detail = "emit target";
        item.documentation = std::string(target.docs);
        item.insertText = item.label;
        item.sortText = sortKey(5, item.label);
        item.replaceLine = context.line;
        item.replaceStartByte = context.replaceStart;
        item.replaceEndByte = context.replaceEnd;
        items.push_back(std::move(item));
    }
    return items;
}

struct VisibleSymbols {
    std::unordered_map<std::string, Symbol> symbols;
    std::unordered_map<std::string, Symbol> globals;
};

VisibleSymbols collectVisible(const CompletionInput &input) {
    VisibleSymbols result;
    if (input.analyzer == nullptr) {
        return result;
    }
    const auto &analyzer = *input.analyzer;
    result.symbols =
        analyzer.symbolsAtPosition(input.fileId, input.line, input.byteColumn);
    if (!analyzer.scopes().empty()) {
        result.globals = analyzer.scopes().front().symbols;
        for (const auto &[name, symbol] : result.globals) {
            if (!result.symbols.contains(name)) {
                result.symbols.emplace(name, symbol);
            }
        }
    }
    return result;
}

std::vector<CompletionItem> instructionItems(const CursorContext &context,
                                             const std::string &prefix,
                                             const VisibleSymbols &visible,
                                             bool insideHandler) {
    (void)insideHandler;
    std::vector<CompletionItem> items;
    for (const auto &[name, symbol] : visible.symbols) {
        if (symbol.kind != Symbol::Kind::Instruction ||
            !startsWithCaseInsensitive(name, prefix)) {
            continue;
        }
        items.push_back(symbolItem(symbol, 3, context.line,
                                   context.replaceStart, context.replaceEnd));
    }
    // There are no unqualified standard-library instructions; common
    // qualifier listing is intentionally empty. Qualifier member completion
    // is handled by the qualifier branch below.
    return items;
}

std::vector<CompletionItem> expressionItems(const CursorContext &context,
                                            const std::string &prefix,
                                            const VisibleSymbols &visible,
                                            bool insideHandler) {
    std::vector<CompletionItem> items;
    std::unordered_set<std::string> seen;

    auto addSymbol = [&](const Symbol &symbol, int tier) {
        if (!startsWithCaseInsensitive(symbol.name, prefix) ||
            !seen.insert(symbol.name).second) {
            return;
        }
        items.push_back(symbolItem(symbol, tier, context.line,
                                   context.replaceStart, context.replaceEnd));
    };

    for (const auto &[name, symbol] : visible.symbols) {
        switch (symbol.kind) {
        case Symbol::Kind::Variable:
        case Symbol::Kind::List: {
            if (isGlobalSymbol(symbol, visible.globals, name)) {
                addSymbol(symbol, 2);
            } else {
                addSymbol(symbol, 0);
            }
            break;
        }
        case Symbol::Kind::Parameter:
            addSymbol(symbol, 1);
            break;
        case Symbol::Kind::Expression:
            addSymbol(symbol, 3);
            break;
        default:
            break;
        }
    }

    if (insideHandler && !visible.symbols.contains(std::string(kDataName))) {
        if (startsWithCaseInsensitive(kDataName, prefix) &&
            seen.insert(std::string(kDataName)).second) {
            Symbol data;
            data.name = std::string(kDataName);
            data.kind = Symbol::Kind::List;
            data.docs = "Built-in list carrying custom event parameters.";
            items.push_back(symbolItem(data, 0, context.line,
                                       context.replaceStart,
                                       context.replaceEnd));
        }
    }

    for (Keyword keyword : {Keyword::TRUE, Keyword::FALSE}) {
        const auto info = keywordInfo(keyword);
        if (!info.has_value() ||
            !startsWithCaseInsensitive(info->text, prefix) ||
            !seen.insert(std::string(info->text)).second) {
            continue;
        }
        CompletionItem item;
        item.label = std::string(info->text);
        item.kind = CompletionKind::Keyword;
        item.detail = "boolean literal";
        item.documentation = std::string(info->docs);
        item.insertText = item.label;
        item.sortText = sortKey(5, item.label);
        item.replaceLine = context.line;
        item.replaceStartByte = context.replaceStart;
        item.replaceEndByte = context.replaceEnd;
        items.push_back(std::move(item));
    }

    return items;
}

std::vector<CompletionItem>
qualifierItems(const CursorContext &context, const std::string &prefix,
               bool socketsMod) {
    std::vector<CompletionItem> items;
    const auto qualifier = JunoSTL::tryQualifierFromString(context.qualifier);
    if (!qualifier.has_value() || !JunoSTL::isQualifierAvailable(*qualifier, socketsMod)) {
        return items;
    }
    const auto operation = context.qualifierAtInstruction
                               ? FunctionInfo::Operations::INSTRUCTION
                               : FunctionInfo::Operations::EXPRESSION;
    for (const auto &function :
         JunoSTL::functions(*qualifier, operation, socketsMod)) {
        if (!startsWithCaseInsensitive(function.identifier, prefix)) {
            continue;
        }
        CompletionItem item;
        item.label = function.identifier;
        item.kind = CompletionKind::Function;
        item.detail = functionDetail(context.qualifier, function);
        item.documentation =
            function.docs.empty() ? item.detail : function.docs;
        item.insertText = function.identifier;
        item.sortText = sortKey(4, item.label);
        item.replaceLine = context.line;
        item.replaceStartByte = context.replaceStart;
        item.replaceEndByte = context.replaceEnd;
        items.push_back(std::move(item));
    }
    return items;
}

std::vector<CompletionItem> importPathItems(const CompletionInput &input,
                                            const CursorContext &context,
                                            const std::string &prefix,
                                            int replaceStart, int replaceEnd) {
    std::vector<CompletionItem> items;
    std::filesystem::path root = input.workspaceRoot.value_or(
        input.documentPath.parent_path());
    if (root.empty()) {
        root = std::filesystem::current_path();
    }
    std::error_code ec;
    if (!std::filesystem::exists(root, ec) ||
        !std::filesystem::is_directory(root, ec)) {
        return items;
    }

    const std::filesystem::path current = normalizePath(input.documentPath);
    const std::filesystem::path baseDir =
        input.documentPath.empty() ? root : input.documentPath.parent_path();

    std::vector<std::string> paths;
    std::filesystem::recursive_directory_iterator iterator(
        root, std::filesystem::directory_options::skip_permission_denied, ec);
    if (ec) {
        return items;
    }
    for (const auto &entry : iterator) {
        std::error_code entryEc;
        if (!entry.is_regular_file(entryEc)) {
            continue;
        }
        if (entry.path().extension() != ".juno") {
            continue;
        }
        if (normalizePath(entry.path()) == current) {
            continue;
        }
        std::error_code relativeEc;
        std::filesystem::path relativePath =
            std::filesystem::relative(entry.path(), baseDir, relativeEc);
        if (relativeEc || relativePath.empty()) {
            relativePath = entry.path().filename();
        }
        paths.push_back(relativePath.generic_string());
    }
    std::sort(paths.begin(), paths.end());
    paths.erase(std::unique(paths.begin(), paths.end()), paths.end());

    for (const auto &path : paths) {
        if (!startsWith(path, prefix)) {
            continue;
        }
        CompletionItem item;
        item.label = path;
        item.kind = CompletionKind::File;
        item.detail = "Juno source file";
        item.documentation = path;
        item.insertText = path;
        item.sortText = sortKey(4, path);
        item.replaceLine = context.line;
        item.replaceStartByte = replaceStart;
        item.replaceEndByte = replaceEnd;
        items.push_back(std::move(item));
    }
    return items;
}

} // namespace

std::vector<CompletionItem> complete(const CompletionInput &input) {
    const auto lines = splitLines(input.text);
    if (input.line < 0 ||
        static_cast<std::size_t>(input.line) >= lines.size()) {
        return {};
    }
    const int byteColumn =
        std::clamp(input.byteColumn, 0,
                   static_cast<int>(lines[static_cast<std::size_t>(input.line)]
                                        .size()));
    CursorContext context =
        analyzeCursor(input.text, input.fileId, input.line, byteColumn);

    const std::string &lineText = lines[static_cast<std::size_t>(input.line)];

    // Inside an import string: suggest workspace .juno files as relative paths.
    std::string importPrefix;
    int importStart = 0;
    int importEnd = 0;
    if (isImportStringContext(context, input.text, lineText, importPrefix,
                              importStart, importEnd)) {
        context.prefix = importPrefix;
        context.replaceStart = importStart;
        context.replaceEnd = importEnd;
        auto items = importPathItems(input, context, importPrefix, importStart,
                                     importEnd);
        sortItems(items);
        return items;
    }

    const std::string &prefix = context.prefix;
    const VisibleSymbols visible = collectVisible(input);
    const bool insideHandler = insideEventHandler(context.prior);

    // After Qualifier. in an instruction or expression context.
    if (context.hasQualifier) {
        auto items = qualifierItems(context, prefix, input.socketsMod);
        sortItems(items);
        return items;
    }

    const Token *lastToken =
        context.prior.empty() ? nullptr : &context.prior.back();

    // After emit ... to: emit targets.
    if (!context.statement.empty() &&
        context.statement.front().type == TokenType::K_EMIT && lastToken != nullptr &&
        lastToken->type == TokenType::K_TO) {
        auto items = emitTargetItems(context, prefix);
        sortItems(items);
        return items;
    }

    // After on / emit (event name position).
    if (lastToken != nullptr &&
        (lastToken->type == TokenType::K_ON ||
         lastToken->type == TokenType::K_EMIT)) {
        auto items = eventItems(context, prefix, input.analyzer);
        sortItems(items);
        return items;
    }

    // After do / do inline (instruction position).
    bool afterDo = false;
    if (lastToken != nullptr) {
        if (lastToken->type == TokenType::K_DO) {
            afterDo = true;
        } else if (lastToken->type == TokenType::K_INLINE &&
                   context.prior.size() >= 2 &&
                   context.prior[context.prior.size() - 2].type ==
                       TokenType::K_DO) {
            afterDo = true;
        }
    }
    if (afterDo) {
        auto items = instructionItems(context, prefix, visible, insideHandler);
        sortItems(items);
        return items;
    }

    // Inside expressions.
    if (isExpressionContext(context)) {
        auto items =
            expressionItems(context, prefix, visible, insideHandler);
        sortItems(items);
        return items;
    }

    // Statement position inside a body.
    if (context.braceDepth > 0) {
        auto items = statementItems(prefix, context.line, context.replaceStart,
                                    context.replaceEnd);
        sortItems(items);
        return items;
    }

    // Top-level declaration position.
    auto items = topLevelItems(prefix, context.line, context.replaceStart,
                               context.replaceEnd);
    sortItems(items);
    return items;
}

} // namespace JunoPL::Lsp
