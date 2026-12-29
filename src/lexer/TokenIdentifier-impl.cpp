module;
#include <algorithm>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
module junopl.lexer.tokens.identifier;
import junopl.metadata;

namespace JunoPL {
namespace {

std::optional<TokenType> tokenTypeFor(Keyword keyword) {
    using enum Keyword;
    switch (keyword) {
    case PROGRAM:
        return TokenType::K_PROGRAM;
    case IMPORT:
        return TokenType::K_IMPORT;
    case AND:
        return TokenType::K_AND;
    case OR:
        return TokenType::K_OR;
    case NOT:
        return TokenType::K_NOT;
    case IF:
        return TokenType::K_IF;
    case ELIF:
        return TokenType::K_ELIF;
    case ELSE:
        return TokenType::K_ELSE;
    case FOR:
        return TokenType::K_FOR;
    case FROM:
        return TokenType::K_FROM;
    case TO:
        return TokenType::K_TO;
    case BY:
        return TokenType::K_BY;
    case REPEAT:
        return TokenType::K_REPEAT;
    case WHILE:
        return TokenType::K_WHILE;
    case BREAK:
        return TokenType::K_BREAK;
    case INSTR:
        return TokenType::K_INSTR;
    case DO:
        return TokenType::K_DO;
    case EXPR:
        return TokenType::K_EXPR;
    case ON:
        return TokenType::K_ON;
    case EMIT:
        return TokenType::K_EMIT;
    case CRAFT:
        return TokenType::K_CRAFT;
    case NEARBY:
        return TokenType::K_NEARBY;
    case SCRIPT:
        return TokenType::K_SCRIPT;
    case VAR:
        return TokenType::K_VAR;
    case LIST:
        return TokenType::K_LIST;
    case INLINE:
        return TokenType::K_INLINE;
    case TRUE:
        return TokenType::TRUE;
    case FALSE:
        return TokenType::FALSE;
    case RECEIVE:
        return TokenType::K_RECEIVE;
    }
    return std::nullopt;
}

} // namespace

TokenType inferToken(const std::string &lexeme) {
    auto keyword = getKeyword(lexeme);
    if (keyword.has_value()) {
        return keyword.value();
    }
    keyword = getOperator(lexeme);
    if (keyword.has_value()) {
        return keyword.value();
    }
    return TokenType::UNKNOWN;
}

std::optional<TokenType> getKeyword(const std::string &lexeme) {
    const auto &keyword = keywordMap.find(lexeme);
    if (keyword == keywordMap.end()) {
        return std::nullopt;
    }
    return keyword->second;
}

std::vector<std::string> keywordSpellings() {
    std::vector<std::string> spellings;
    spellings.reserve(keywordMap.size());
    for (const auto &[text, type] : keywordMap) {
        spellings.push_back(text);
    }
    std::sort(spellings.begin(), spellings.end());
    return spellings;
}

std::optional<TokenType> getOperator(const std::string &lexeme) {
    const auto &operatorSymbol = operatorMap.find(lexeme);
    if (operatorSymbol == operatorMap.end()) {
        return std::nullopt;
    }
    return operatorSymbol->second;
}

std::unordered_map<std::string, TokenType, string_hash, std::equal_to<>>
    keywordMap = [] {
        std::unordered_map<std::string, TokenType, string_hash, std::equal_to<>>
            map;
        const auto allKeywords = keywords();
        map.reserve(allKeywords.size());
        for (const auto &keyword : allKeywords) {
            if (const auto type = tokenTypeFor(keyword.id); type.has_value()) {
                map.emplace(std::string(keyword.text), *type);
            }
        }
        return map;
    }();

std::unordered_map<std::string, TokenType, string_hash, std::equal_to<>>
    operatorMap = {{"+", TokenType::OP_PLUS},
                   {"-", TokenType::OP_MINUS},
                   {"*", TokenType::OP_MULT},
                   {"/", TokenType::OP_DIVIDE},
                   {"+=", TokenType::OP_PLUS_EQUAL},
                   {"-=", TokenType::OP_MINUS_EQUAL},
                   {"*=", TokenType::OP_MULT_EQUAL},
                   {"/=", TokenType::OP_DIVIDE_EQUAL},
                   {"=", TokenType::OP_EQUAL},
                   {"(", TokenType::OP_PAR_OP},
                   {")", TokenType::OP_PAR_CLO},
                   {"{", TokenType::OP_BRAC_OP},
                   {"}", TokenType::OP_BRAC_CLO},
                   {"%", TokenType::OP_MOD},
                   {".", TokenType::OP_DOT},
                   {"==", TokenType::OP_COMP_EQ},
                   {"!=", TokenType::OP_COMP_NOT_EQ},
                   {">", TokenType::OP_COMP_GREATER},
                   {"<", TokenType::OP_COMP_LESS},
                   {">=", TokenType::OP_COMP_GREATER_EQ},
                   {"<=", TokenType::OP_COMP_LESS_EQ},
                   {"!", TokenType::K_NOT},
                   {"?", TokenType::OP_QUESTION}};
}