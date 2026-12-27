module;
#include <memory>
#include <optional>
module junopl.parser;
import junopl.lexer.tokens;
import junopl.parser.error;
import junopl.parser.nodes;
import junopl.parser.nodes.statements;

namespace JunoPL {
template <typename T> void addStatement(Body &body, T &&statement) {
    Statements stmt;
    stmt.statement = std::forward<T>(statement);
    body.body.push_back(std::make_unique<Statements>(std::move(stmt)));
}

std::optional<Body> Parser::parseBody(TokenList &tokens) {
    mTokens = &tokens;

    auto openBrace = expectToken(TokenType::OP_CBRAC_OP);
    if (!openBrace) {
        recoverTo(TokenType::OP_CBRAC_CLO);
        return std::nullopt;
    }

    Body body;
    body.loc = locationOf(*openBrace);

    while (!mTokens->empty() &&
           mTokens->current().type != TokenType::OP_CBRAC_CLO) {
        beginStatement();
        const auto before = mTokens->remaining().size();

        switch (mTokens->current().type) {
        case TokenType::K_VAR: {
            if (auto varDecl = parseVarDeclaration(tokens)) {
                addStatement(body, std::move(varDecl.value()));
            } else {
                recoverTo(TokenType::OP_SEMICOLON);
            }
            break;
        }
        case TokenType::K_LIST: {
            if (auto listDecl = parseListDeclaration(tokens)) {
                addStatement(body, std::move(listDecl.value()));
            } else {
                recoverTo(TokenType::OP_SEMICOLON);
            }
            break;
        }
        case TokenType::K_DO: {
            if (auto doStmt = parseDoInstruction(tokens)) {
                addStatement(body, std::move(doStmt.value()));
            } else {
                recoverTo(TokenType::OP_SEMICOLON);
            }
            break;
        }
        case TokenType::K_EMIT: {
            if (auto emitEv = parseEmitEvent(tokens)) {
                addStatement(body, std::move(emitEv.value()));
            } else {
                recoverTo(TokenType::OP_SEMICOLON);
            }
            break;
        }
        case TokenType::K_IF: {
            if (auto condStmt = parseConditionalStatement(tokens)) {
                addStatement(body, std::move(condStmt.value()));
            } else {
                recoverTo(TokenType::OP_CBRAC_CLO);
            }
            break;
        }
        case TokenType::K_REPEAT: {
            if (auto repeatLoop = parseRepeatLoop(tokens)) {
                addStatement(body, std::move(repeatLoop.value()));
            } else {
                recoverTo(TokenType::OP_CBRAC_CLO);
            }
            break;
        }
        case TokenType::K_WHILE: {
            if (auto whileLoop = parseWhileLoop(tokens)) {
                addStatement(body, std::move(whileLoop.value()));
            } else {
                recoverTo(TokenType::OP_CBRAC_CLO);
            }
            break;
        }
        case TokenType::K_FOR: {
            if (auto forLoop = parseForLoop(tokens)) {
                addStatement(body, std::move(forLoop.value()));
            } else {
                recoverTo(TokenType::OP_CBRAC_CLO);
            }
            break;
        }
        case TokenType::K_BREAK: {
            if (auto breakStmt = parseBreakStatement(tokens)) {
                addStatement(body, std::move(breakStmt.value()));
            } else {
                recoverTo(TokenType::OP_SEMICOLON);
            }
            break;
        }
        case TokenType::IDENT: {
            if (auto varAssign = parseVarAssignment(tokens)) {
                addStatement(body, std::move(varAssign.value()));
            } else {
                recoverTo(TokenType::OP_SEMICOLON);
            }
            break;
        }
        default: {
            pushError(ParserError::UnexpectedToken(
                mTokens->current(),
                {TokenType::K_VAR, TokenType::K_LIST, TokenType::K_DO,
                 TokenType::K_IF, TokenType::K_EMIT, TokenType::K_REPEAT,
                 TokenType::K_WHILE, TokenType::K_FOR, TokenType::K_BREAK,
                 TokenType::IDENT}));
            recoverTo(TokenType::OP_SEMICOLON);
            break;
        }
        }

        // Guarantee progress even if a handler failed without consuming a
        // token, or recovery stopped on a token the caller cannot handle.
        if (!mTokens->empty() && mTokens->remaining().size() == before) {
            mTokens->advance();
        }
    }

    if (mTokens->empty()) {
        pushError(ParserError::EmptyTokenList(TokenType::OP_CBRAC_CLO));
        return body;
    }

    // The loop only exits on the closing brace or EOF.
    if (!mTokens->empty()) {
        body.endLoc = locationOf(mTokens->current());
    }
    mTokens->advance();
    return body;
}
}
