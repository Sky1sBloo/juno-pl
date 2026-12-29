module;
#include <optional>
module junopl.parser;

namespace JunoPL {
std::optional<DoInstruction>
Parser::parseDoInstruction(TokenList &tokens) {
    mTokens = &tokens;

    auto doToken = expectToken(TokenType::K_DO);
    if (!doToken) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    // Optional inline keyword: do inline await(...);
    bool isInline = false;
    if (!mTokens->empty() && mTokens->current().type == TokenType::K_INLINE) {
        mTokens->advance();
        isInline = true;
    }

    auto ident = expectToken(TokenType::IDENT);
    if (!ident) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    DoInstruction instr;
    instr.isInline = isInline;

    instr.identifier = ident->value;
    instr.identifierLoc = locationOf(*ident);

    // Check for qualified identifier: identifier.identifier
    if (!mTokens->empty() && mTokens->current().type == TokenType::OP_DOT) {
        mTokens->advance();
        auto methodName = expectToken(TokenType::IDENT);
        if (!methodName) {
            recoverTo(TokenType::OP_SEMICOLON);
            return std::nullopt;
        }
        instr.qualifier = instr.identifier;
        instr.identifier = methodName->value;
        instr.identifierLoc = locationOf(*methodName);
    }

    auto params = parseParamExpr(tokens);
    if (!params) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    if (!expectToken(TokenType::OP_SEMICOLON)) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    instr.params = std::move(params.value());
    instr.loc = locationOf(*doToken);
    return instr;
}
}
