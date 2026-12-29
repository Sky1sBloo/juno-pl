module;
#include <optional>
module junopl.parser;
import junopl.lexer.tokens;
import junopl.parser.error;
import junopl.parser.nodes.expressions;
import junopl.parser.nodes.statements;

namespace JunoPL {
std::optional<FunctionNode> Parser::parseFunction(TokenList &tokens) {
    mTokens = &tokens;

    auto instrToken = expectToken(TokenType::K_INSTR);
    if (!instrToken) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    auto identifier = expectToken(TokenType::IDENT);
    if (!identifier) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    FunctionNode node;
    auto params = parseParam(tokens, &node.paramLocs);
    if (!params) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    auto body = parseBody(tokens);
    if (!body) {
        return std::nullopt;
    }

    node.identifier = identifier->value;
    node.identifierLoc = locationOf(*identifier);
    node.params = std::move(params.value());
    node.body = std::move(body.value());
    node.loc = locationOf(*instrToken);
    node.docs = linkCommentForNode(node.loc);
    return node;
}
}
