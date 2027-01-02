module;

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module junopl.lsp.symbols;

import junopl.common.location;
import junopl.diagnostics.sourcefile;
import junopl.lexer;
import junopl.lexer.tokens;
import junopl.lsp.position;
import junopl.metadata;
import junopl.moduleloader;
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

SourceFile fallbackSourceFile(const FeatureInput &input) {
    SourceFile file;
    file.path = input.documentPath;
    file.sourceLines = splitLines(input.text);
    return file;
}

const SourceFile *sourceFileFor(const FeatureInput &input,
                                const SourceFile &fallback, int fileId) {
    const int resolved = fileId >= 0 ? fileId : input.fileId;
    if (input.files != nullptr && resolved >= 0 &&
        static_cast<std::size_t>(resolved) < input.files->size()) {
        return &(*input.files)[static_cast<std::size_t>(resolved)];
    }
    if (resolved == input.fileId) {
        return &fallback;
    }
    return nullptr;
}

int toUtf16Column(const SourceFile *file, int line, int byteColumn) {
    if (file == nullptr) {
        return byteColumn < 0 ? 0 : byteColumn;
    }
    return byteColumnToUtf16(*file, line, byteColumn);
}

Range rangeFor(const FeatureInput &input, const SourceFile &fallback,
               const SourceLocation &loc) {
    const int line = loc.line >= 0 ? loc.line : 0;
    const int startByte = loc.colStart >= 0 ? loc.colStart : 0;
    const int endByte = loc.colEnd >= startByte ? loc.colEnd : startByte;
    const SourceFile *file = sourceFileFor(input, fallback, loc.fileId);
    const int startCharacter = toUtf16Column(file, line, startByte);
    const int endCharacter = toUtf16Column(file, line, endByte);
    return Range{Position{line, startCharacter},
                 Position{line, std::max(startCharacter, endCharacter)}};
}

bool tokenContains(const SourceLocation &loc, int fileId, int line,
                   int byteColumn) {
    if (loc.fileId != fileId || loc.line != line || loc.colStart < 0) {
        return false;
    }
    if (loc.colEnd > loc.colStart) {
        return byteColumn >= loc.colStart && byteColumn < loc.colEnd;
    }
    return byteColumn == loc.colStart;
}

std::string symbolKindName(Symbol::Kind kind) {
    switch (kind) {
    case Symbol::Kind::Variable:
        return "variable";
    case Symbol::Kind::List:
        return "list";
    case Symbol::Kind::Parameter:
        return "parameter";
    case Symbol::Kind::Instruction:
        return "instruction";
    case Symbol::Kind::Expression:
        return "expression";
    case Symbol::Kind::Event:
        return "event";
    }
    return "symbol";
}

bool isCallable(Symbol::Kind kind) {
    return kind == Symbol::Kind::Instruction ||
           kind == Symbol::Kind::Expression || kind == Symbol::Kind::Event;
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

std::string symbolSignature(const Symbol &symbol) {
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

std::string declarationFilePath(const FeatureInput &input,
                                const Symbol &symbol) {
    if (!symbol.fileName.empty()) {
        return symbol.fileName;
    }
    const SourceLocation &loc =
        symbol.declaredAt.isValid() ? symbol.declaredAt : symbol.nameLoc;
    if (input.files != nullptr && loc.fileId >= 0 &&
        static_cast<std::size_t>(loc.fileId) < input.files->size()) {
        return (*input.files)[static_cast<std::size_t>(loc.fileId)]
            .path.string();
    }
    return input.documentPath.string();
}

std::string declarationDescription(const FeatureInput &input,
                                   const Symbol &symbol) {
    const SourceLocation &loc =
        symbol.nameLoc.isValid() ? symbol.nameLoc : symbol.declaredAt;
    const std::string file = declarationFilePath(input, symbol);
    if (!file.empty() && loc.isValid()) {
        return std::format("Declared in `{}` at line {}, column {}", file,
                           loc.line + 1, std::max(0, loc.colStart) + 1);
    }
    if (!file.empty()) {
        return std::format("Declared in `{}`", file);
    }
    return {};
}

std::string userSymbolHover(const FeatureInput &input, const Symbol &symbol) {
    const std::string kind = symbolKindName(symbol.kind);
    const std::string signature = symbolSignature(symbol);
    std::string markdown = std::format("**{}** `{}`", kind, symbol.name);
    markdown += std::format("\n\nSignature: `{}`", signature);
    if (isCallable(symbol.kind)) {
        markdown += std::format("\n\nArity: {}", symbol.arity);
    }
    const std::string declaration = declarationDescription(input, symbol);
    if (!declaration.empty()) {
        markdown += "\n\n" + declaration;
    }
    if (!symbol.docs.empty()) {
        markdown += "\n\n" + symbol.docs;
    }
    return markdown;
}

std::string signatureParameters(const Signature &signature) {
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

std::string stdlibHover(const std::string &qualifier,
                        const FunctionInfo &function) {
    const std::string operation =
        function.operation == FunctionInfo::Operations::INSTRUCTION
            ? "instruction"
            : "expression";
    const std::string resolvedQualifier =
        qualifier.empty() ? JunoSTL::qualifierToString(function.qualifier)
                          : qualifier;
    const std::string name =
        std::format("{}.{}", resolvedQualifier, function.identifier);
    std::string markdown = std::format("**{}** `{}`", operation, name);

    std::vector<std::string> signatures;
    for (const auto &signature : function.signatures) {
        signatures.push_back(
            std::format("{}({})", name, signatureParameters(signature)));
    }
    if (signatures.empty()) {
        signatures.push_back(name);
    }
    markdown += "\n\nSignatures:";
    for (const auto &signature : signatures) {
        markdown += std::format("\n- `{}`", signature);
    }
    if (!function.docs.empty()) {
        markdown += "\n\n" + function.docs;
    }
    return markdown;
}

std::optional<KeywordInfo> keywordForToken(const Token &token) {
    if (token.type == TokenType::STR || token.type == TokenType::NUM ||
        token.type == TokenType::IDENT) {
        return std::nullopt;
    }
    for (const auto &info : keywords()) {
        if (info.text == token.value) {
            return info;
        }
    }
    return std::nullopt;
}

std::string keywordHover(const KeywordInfo &info) {
    return std::format("**keyword** `{}` — {}", info.text, info.docs);
}

std::optional<HoverResult> keywordHoverAt(const FeatureInput &input,
                                          const SourceFile &fallback) {
    Lexer lexer;
    auto lexOutput = lexer.tokenize(input.text, input.fileId);
    for (const Token &token : lexOutput.tokens.remaining()) {
        if (!tokenContains(token.loc, input.fileId, input.line,
                           input.byteColumn)) {
            continue;
        }
        const auto info = keywordForToken(token);
        if (!info.has_value()) {
            return std::nullopt;
        }
        return HoverResult{keywordHover(*info),
                           rangeFor(input, fallback, token.loc)};
    }
    return std::nullopt;
}

std::optional<DefinitionResult> importDefinitionAt(const FeatureInput &input,
                                                   const SourceFile &fallback) {
    (void)fallback;
    if (input.imports == nullptr || input.imports->empty()) {
        return std::nullopt;
    }

    Lexer lexer;
    auto lexOutput = lexer.tokenize(input.text, input.fileId);
    std::vector<Token> tokens;
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        tokens.push_back(lexOutput.tokens.at(i));
    }

    for (const auto &edge : *input.imports) {
        if (edge.fromFileId != input.fileId) {
            continue;
        }
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            const Token &importToken = tokens[i];
            if (importToken.type != TokenType::K_IMPORT ||
                importToken.loc.line != edge.loc.line ||
                importToken.loc.colStart != edge.loc.colStart) {
                continue;
            }
            for (std::size_t j = i + 1; j < tokens.size(); ++j) {
                const Token &stringToken = tokens[j];
                if (stringToken.type != TokenType::STR) {
                    break;
                }
                // String token columns cover the contents (and closing quote);
                // include the opening quote for cursor placement as well.
                const int start = std::max(0, stringToken.loc.colStart - 1);
                if (stringToken.loc.line == input.line &&
                    input.byteColumn >= start &&
                    input.byteColumn <= stringToken.loc.colEnd) {
                    std::filesystem::path targetPath;
                    if (input.files != nullptr && edge.targetFileId >= 0 &&
                        static_cast<std::size_t>(edge.targetFileId) <
                            input.files->size()) {
                        targetPath = (*input.files)[static_cast<std::size_t>(
                                                        edge.targetFileId)]
                                         .path;
                    }
                    if (targetPath.empty()) {
                        targetPath =
                            input.documentPath.parent_path() / edge.path;
                    }
                    return DefinitionResult{
                        std::move(targetPath),
                        Range{Position{0, 0}, Position{0, 0}}};
                }
                break;
            }
        }
    }
    return std::nullopt;
}

} // namespace

std::optional<HoverResult> hoverAt(const FeatureInput &input) {
    if (input.analyzer != nullptr) {
        const auto reference = input.analyzer->resolveAtPosition(
            input.fileId, input.line, input.byteColumn);
        if (reference.has_value()) {
            if (!reference->isResolved()) {
                return std::nullopt;
            }
            const SourceFile fallback = fallbackSourceFile(input);
            const Range range = rangeFor(input, fallback, reference->loc);
            if (reference->symbol.has_value()) {
                return HoverResult{userSymbolHover(input, *reference->symbol),
                                   range};
            }
            if (reference->stdlib.has_value()) {
                return HoverResult{
                    stdlibHover(reference->qualifier, *reference->stdlib),
                    range};
            }
            return std::nullopt;
        }
    }

    const SourceFile fallback = fallbackSourceFile(input);
    return keywordHoverAt(input, fallback);
}

std::vector<DefinitionResult> definitionAt(const FeatureInput &input) {
    if (input.analyzer != nullptr) {
        const auto reference = input.analyzer->resolveAtPosition(
            input.fileId, input.line, input.byteColumn);
        if (reference.has_value()) {
            if (!reference->symbol.has_value()) {
                return {};
            }
            const Symbol &symbol = *reference->symbol;
            const SourceLocation &target = symbol.declaredAt.isValid()
                                               ? symbol.declaredAt
                                               : symbol.nameLoc;
            if (!target.isValid()) {
                return {};
            }
            const SourceFile fallback = fallbackSourceFile(input);
            std::filesystem::path path;
            if (!symbol.fileName.empty()) {
                path = symbol.fileName;
            } else {
                const int targetFileId =
                    target.fileId >= 0 ? target.fileId : input.fileId;
                if (input.files != nullptr && targetFileId >= 0 &&
                    static_cast<std::size_t>(targetFileId) <
                        input.files->size()) {
                    path =
                        (*input.files)[static_cast<std::size_t>(targetFileId)]
                            .path;
                }
            }
            if (path.empty()) {
                path = input.documentPath;
            }
            return {DefinitionResult{std::move(path),
                                     rangeFor(input, fallback, target)}};
        }
    }

    const SourceFile fallback = fallbackSourceFile(input);
    if (auto import = importDefinitionAt(input, fallback); import.has_value()) {
        return {std::move(*import)};
    }
    return {};
}

} // namespace JunoPL::Lsp
