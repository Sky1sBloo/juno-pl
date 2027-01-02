module;

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module junopl.lsp.symbols;

import junopl.lexer;
import junopl.lexer.tokens;
import junopl.semantic;
import junopl.stl;

namespace JunoPL::Lsp {
namespace {

bool tokenBeforeCursor(const Token &token, int line, int byteColumn) {
    return token.loc.line < line ||
           (token.loc.line == line && token.loc.colEnd <= byteColumn);
}

bool isDeclarationHeader(TokenType type) {
    return type == TokenType::K_INSTR || type == TokenType::K_EXPR ||
           type == TokenType::K_ON || type == TokenType::K_RECEIVE;
}

struct CallSite {
    std::size_t calleeStart = 0;
    std::size_t nameIndex = 0;
    std::string qualifier;
    std::string name;
    bool instruction = false;
    bool emit = false;
};

std::optional<CallSite>
calleeBeforeParen(const std::vector<Token> &tokens, std::size_t openIndex) {
    if (openIndex == 0) {
        return std::nullopt;
    }
    const std::size_t nameIndex = openIndex - 1;
    if (tokens[nameIndex].type != TokenType::IDENT) {
        return std::nullopt;
    }

    CallSite site;
    site.nameIndex = nameIndex;
    site.calleeStart = nameIndex;
    site.name = tokens[nameIndex].value;

    if (nameIndex >= 2 && tokens[nameIndex - 1].type == TokenType::OP_DOT &&
        tokens[nameIndex - 2].type == TokenType::IDENT) {
        site.qualifier = tokens[nameIndex - 2].value;
        site.calleeStart = nameIndex - 2;
    }

    if (site.calleeStart > 0) {
        const TokenType previous = tokens[site.calleeStart - 1].type;
        if (previous == TokenType::K_DO) {
            site.instruction = true;
        } else if (previous == TokenType::K_INLINE &&
                   site.calleeStart >= 2 &&
                   tokens[site.calleeStart - 2].type == TokenType::K_DO) {
            site.instruction = true;
        } else if (previous == TokenType::K_EMIT) {
            site.emit = true;
        }
    }
    return site;
}

int activeArgumentIndex(const std::vector<Token> &tokens,
                        std::size_t openIndex) {
    int parenDepth = 0;
    int bracketDepth = 0;
    int braceDepth = 0;
    int commas = 0;
    for (std::size_t i = openIndex + 1; i < tokens.size(); ++i) {
        switch (tokens[i].type) {
        case TokenType::OP_PAR_OP:
            ++parenDepth;
            break;
        case TokenType::OP_PAR_CLO:
            if (parenDepth > 0) {
                --parenDepth;
            }
            break;
        case TokenType::OP_BRAC_OP:
            ++bracketDepth;
            break;
        case TokenType::OP_BRAC_CLO:
            if (bracketDepth > 0) {
                --bracketDepth;
            }
            break;
        case TokenType::OP_CBRAC_OP:
            ++braceDepth;
            break;
        case TokenType::OP_CBRAC_CLO:
            if (braceDepth > 0) {
                --braceDepth;
            }
            break;
        case TokenType::OP_COMMA:
            if (parenDepth == 0 && bracketDepth == 0 && braceDepth == 0) {
                ++commas;
            }
            break;
        default:
            break;
        }
    }
    return commas;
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

std::string combineDocumentation(std::string_view docs,
                                 std::string_view arities) {
    if (arities.empty()) {
        return std::string(docs);
    }
    std::string result(docs);
    if (!result.empty()) {
        result += "\n\n";
    }
    result += "Arity: ";
    result += arities;
    return result;
}

std::string describeArity(std::size_t arity) {
    return std::format("{} argument{}", arity, arity == 1 ? "" : "s");
}

bool sameSignature(const Signature &a, const Signature &b) {
    if (a.variadic != b.variadic ||
        a.parameters.size() != b.parameters.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.parameters.size(); ++i) {
        if (a.parameters[i].name != b.parameters[i].name) {
            return false;
        }
    }
    return true;
}

int clampActiveParameter(int active, std::size_t parameterCount) {
    if (parameterCount == 0) {
        return 0;
    }
    const int last = static_cast<int>(parameterCount - 1);
    if (active < 0) {
        return 0;
    }
    return std::min(active, last);
}

SignatureHelpParameter
parameterFor(const ParameterInfo &parameter, std::size_t index) {
    SignatureHelpParameter result;
    result.label = parameter.name.empty()
                       ? std::format("arg{}", index + 1)
                       : parameter.name;
    result.documentation = parameter.docs;
    return result;
}

std::optional<SignatureHelpResult>
stdlibSignatureHelp(const CallSite &site, int activeArgument, bool socketsMod) {
    const auto operation = site.instruction
                               ? FunctionInfo::Operations::INSTRUCTION
                               : FunctionInfo::Operations::EXPRESSION;
    const auto function =
        JunoSTL::find(site.qualifier, site.name, operation, socketsMod);
    if (!function.has_value()) {
        return std::nullopt;
    }

    // Prefer the signature that accepts the argument currently being typed.
    std::optional<Signature> selected;
    std::size_t activeSignature = 0;
    for (std::size_t count :
         {static_cast<std::size_t>(activeArgument + 1),
          static_cast<std::size_t>(std::max(0, activeArgument))}) {
        selected =
            JunoSTL::signatureFor(site.qualifier, site.name, operation, count,
                                  socketsMod);
        if (selected.has_value()) {
            break;
        }
    }
    if (selected.has_value()) {
        for (std::size_t i = 0; i < function->signatures.size(); ++i) {
            if (sameSignature(function->signatures[i], *selected)) {
                activeSignature = i;
                break;
            }
        }
    }

    SignatureHelpResult result;
    result.arities = function->describeArities();
    const std::string documentation =
        combineDocumentation(function->docs, result.arities);

    for (const auto &signature : function->signatures) {
        SignatureHelpSignature entry;
        std::vector<std::string> parameterLabels;
        for (std::size_t i = 0; i < signature.parameters.size(); ++i) {
            auto parameter = parameterFor(signature.parameters[i], i);
            parameterLabels.push_back(parameter.label);
            entry.parameters.push_back(std::move(parameter));
        }
        if (signature.variadic) {
            parameterLabels.emplace_back("...");
            entry.parameters.push_back(
                SignatureHelpParameter{"...", "Additional arguments."});
        }
        entry.label = std::format("{}.{}({})", site.qualifier, site.name,
                                  join(parameterLabels, ", "));
        entry.documentation = documentation;
        entry.arities = result.arities;
        result.signatures.push_back(std::move(entry));
    }

    if (result.signatures.empty()) {
        SignatureHelpSignature entry;
        entry.label = std::format("{}.{}", site.qualifier, site.name);
        entry.documentation = documentation;
        entry.arities = result.arities;
        result.signatures.push_back(std::move(entry));
    }

    result.activeSignature = static_cast<int>(activeSignature);
    const auto &active =
        result.signatures[static_cast<std::size_t>(activeSignature)];
    result.activeParameter =
        clampActiveParameter(activeArgument, active.parameters.size());
    return result;
}

const char *symbolKindName(Symbol::Kind kind) {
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

bool matchesExpectedKind(Symbol::Kind kind, const CallSite &site) {
    if (site.emit) {
        return kind == Symbol::Kind::Event;
    }
    if (site.instruction) {
        return kind == Symbol::Kind::Instruction;
    }
    return kind == Symbol::Kind::Expression;
}

std::optional<SignatureHelpResult>
userCallableSignatureHelp(const FeatureInput &input, const CallSite &site,
                          int activeArgument) {
    if (input.analyzer == nullptr) {
        return std::nullopt;
    }
    const auto visible = input.analyzer->symbolsAtPosition(
        input.fileId, input.line, input.byteColumn);
    const auto found = visible.find(site.name);
    if (found == visible.end()) {
        return std::nullopt;
    }
    const Symbol &symbol = found->second;
    if (!matchesExpectedKind(symbol.kind, site)) {
        return std::nullopt;
    }

    SignatureHelpSignature entry;
    const std::size_t parameterCount =
        std::max(symbol.arity, symbol.parameters.size());
    std::vector<std::string> parameterLabels;
    for (std::size_t i = 0; i < parameterCount; ++i) {
        std::string label =
            i < symbol.parameters.size() && !symbol.parameters[i].empty()
                ? symbol.parameters[i]
                : std::format("arg{}", i + 1);
        parameterLabels.push_back(label);
        entry.parameters.push_back(
            SignatureHelpParameter{std::move(label), {}});
    }
    entry.label =
        std::format("{}({})", symbol.name, join(parameterLabels, ", "));
    entry.arities = describeArity(symbol.arity);
    entry.documentation =
        combineDocumentation(symbol.docs, entry.arities);

    SignatureHelpResult result;
    result.arities = entry.arities;
    result.signatures.push_back(std::move(entry));
    result.activeSignature = 0;
    result.activeParameter = clampActiveParameter(
        activeArgument, result.signatures.front().parameters.size());
    return result;
}

} // namespace

std::optional<SignatureHelpResult> signatureHelpAt(const FeatureInput &input) {
    Lexer lexer;
    auto lexOutput = lexer.tokenize(input.text, input.fileId);
    std::vector<Token> tokens;
    tokens.reserve(lexOutput.tokens.size());
    for (std::size_t i = 0; i < lexOutput.tokens.size(); ++i) {
        const Token &token = lexOutput.tokens.at(i);
        if (tokenBeforeCursor(token, input.line, input.byteColumn)) {
            tokens.push_back(token);
        }
    }

    int parenDepth = 0;
    for (std::size_t cursor = tokens.size(); cursor-- > 0;) {
        const Token &token = tokens[cursor];
        if (token.type == TokenType::OP_PAR_CLO) {
            ++parenDepth;
            continue;
        }
        if (token.type != TokenType::OP_PAR_OP) {
            continue;
        }
        if (parenDepth > 0) {
            --parenDepth;
            continue;
        }

        const auto site = calleeBeforeParen(tokens, cursor);
        if (!site.has_value()) {
            // Parenthesized expression, not a call; keep looking outward for
            // an enclosing call.
            continue;
        }
        if (site->calleeStart > 0 &&
            isDeclarationHeader(tokens[site->calleeStart - 1].type)) {
            return std::nullopt;
        }

        const int activeArgument = activeArgumentIndex(tokens, cursor);
        if (!site->qualifier.empty()) {
            return stdlibSignatureHelp(*site, activeArgument, input.socketsMod);
        }
        // An unqualified call is a user-defined callable. Stop here even when
        // it cannot be resolved so an outer call is not reported by mistake.
        return userCallableSignatureHelp(input, *site, activeArgument);
    }
    return std::nullopt;
}

} // namespace JunoPL::Lsp
