module;
#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>
module junopl.parser;
import junopl.lexer.tokens;
import junopl.parser.nodes;
import junopl.parser.error;
import junopl.parser.docs;

namespace JunoPL {

std::optional<Token> Parser::expectToken(TokenType expectedType, bool advance) {
    if (mTokens->empty()) {
        pushError(ParserError::EmptyTokenList(expectedType));
        return std::nullopt;
    }

    Token token = mTokens->current();
    if (token.type != expectedType) {
        pushError(ParserError::UnexpectedToken(token, expectedType));
        return std::nullopt;
    }

    if (advance) {
        mTokens->advance();
    }
    return token;
}

std::optional<Token>
Parser::expectToken(std::initializer_list<TokenType> expectedTypes,
                    bool advance) {
    if (mTokens->empty()) {
        pushError(ParserError::EmptyTokenList(expectedTypes));
        return std::nullopt;
    }

    Token token = mTokens->current();
    bool found = false;
    for (TokenType type : expectedTypes) {
        if (token.type == type) {
            found = true;
            break;
        }
    }
    if (!found) {
        pushError(ParserError::UnexpectedToken(token, expectedTypes));
        return std::nullopt;
    }

    if (advance) {
        mTokens->advance();
    }
    return token;
}

void Parser::recoverTo(TokenType stopType) { recoverTo({stopType}); }

void Parser::recoverTo(std::initializer_list<TokenType> stopTypes) {
    int braceDepth = 0;
    while (!mTokens->empty()) {
        TokenType type = mTokens->current().type;

        if (type == TokenType::OP_CBRAC_OP) {
            ++braceDepth;
            mTokens->advance();
            continue;
        } else if (type == TokenType::OP_CBRAC_CLO) {
            if (braceDepth > 0) {
                --braceDepth;
                mTokens->advance();
                continue;
            }
            return;
        }

        if (braceDepth == 0) {
            if (type == TokenType::OP_SEMICOLON) {
                mTokens->advance();
                return;
            }
            if (std::ranges::contains(stopTypes, type) ||
                isStatementSyncKeyword(type)) {
                return; // leave next statement/keyword for the caller
            }
        }
        mTokens->advance();
    }
}

bool Parser::isStatementSyncKeyword(TokenType tokenType) {
    switch (tokenType) {
    case TokenType::K_VAR:
    case TokenType::K_LIST:
    case TokenType::K_DO:
    case TokenType::K_IF:
    case TokenType::K_ELIF:
    case TokenType::K_ELSE:
    case TokenType::K_EMIT:
    case TokenType::K_REPEAT:
    case TokenType::K_WHILE:
    case TokenType::K_FOR:
    case TokenType::K_BREAK:
    case TokenType::K_INSTR:
    case TokenType::K_ON:
    case TokenType::K_EXPR:
    case TokenType::K_RECEIVE:
    case TokenType::K_IMPORT:
    case TokenType::K_PROGRAM:
        return true;
    default:
        return false;
    }
}

SourceLocation Parser::locationOf(const Token &token) { return token.loc; }

void Parser::pushError(ParserError error) {
    if (mStatementHasError)
        return;
    mStatementHasError = true;
    mErrors.emplace_back(std::move(error));
}

std::string Parser::linkCommentForNode(SourceLocation location) {
    if (!mTokens || location.line <= 0) {
        return {};
    }

    const std::span<const Comment> comments = mTokens->comments();

    // Find the nearest documentation comment before the declaration.
    std::optional<std::size_t> candidateIndex;
    for (std::size_t i = comments.size(); i-- > 0;) {
        const Comment &comment = comments[i];
        if (comment.locRange.fileId != location.fileId ||
            comment.locRange.end.line >= location.line ||
            !comment.isDoc) {
            continue;
        }
        candidateIndex = i;
        break;
    }
    if (!candidateIndex.has_value()) {
        return {};
    }

    const std::size_t firstIndex = *candidateIndex;
    const Comment &nearest = comments[firstIndex];
    if (mTokens->isCommentClaimed(firstIndex) ||
        nearest.locRange.end.line != location.line - 1) {
        return {};
    }

    // A block comment can be followed by code on its closing line. In that
    // case it belongs to that line, not to the declaration below it.
    for (std::size_t i = 0; i < mTokens->size(); ++i) {
        const Token &token = mTokens->at(i);
        if (token.loc.fileId == location.fileId &&
            token.loc.line == nearest.locRange.end.line &&
            token.loc.colStart >= nearest.locRange.end.colEnd) {
            return {};
        }
    }

    // Walk backwards through contiguous documentation comments.
    std::vector<std::size_t> selected{firstIndex};
    int expectedPreviousEnd = nearest.locRange.start.line - 1;
    for (std::size_t i = firstIndex; i-- > 0;) {
        const Comment &previous = comments[i];
        if (previous.locRange.fileId != location.fileId) {
            continue;
        }
        if (!previous.isDoc ||
            previous.locRange.end.line != expectedPreviousEnd ||
            mTokens->isCommentClaimed(i)) {
            break;
        }
        selected.push_back(i);
        expectedPreviousEnd = previous.locRange.start.line - 1;
    }

    std::ranges::reverse(selected);
    for (std::size_t index : selected) {
        if (mTokens->claimComment(index)) {
            continue;
        }
        return {};
    }

    std::string docs;
    bool first = true;
    for (std::size_t index : selected) {
        if (!first) {
            docs.push_back('\n');
        }
        docs += normalizeComment(comments[index]);
        first = false;
    }

    while (!docs.empty() && (docs.front() == '\n' || docs.back() == '\n')) {
        if (docs.front() == '\n') {
            docs.erase(docs.begin());
        }
        if (!docs.empty() && docs.back() == '\n') {
            docs.pop_back();
        }
    }
    return docs;
}

void Parser::beginStatement() { mStatementHasError = false; }

Parser::Output Parser::parse(TokenList &tokens, int fileId) {
    mTokens = &tokens;
    mFileId = fileId;
    mErrors.clear();
    beginStatement();

    // Every error raised while parsing this token list belongs to the same
    // file. Stamp them on the way out so the sub-parsers do not each need the
    // file identity.
    auto finish = [this](Output &output) {
        for (auto &error : mErrors) {
            error.setFileId(mFileId);
        }
        output.errors = std::move(mErrors);
    };

    Output output;
    if (tokens.empty()) {
        pushError(ParserError{ParserError::Type::EMPTY_TOKENS,
                              "Parser received empty tokens"});
        finish(output);
        return output;
    }

    RootNode root;

    // Parse program name
    if (tokens.current().type == TokenType::K_PROGRAM) {
        root.loc = locationOf(tokens.current());
        if (auto programName = handleProgramName()) {
            root.programName = programName.value();
        }
    } else {
        pushError(ParserError::UnexpectedToken(tokens.current(),
                                               TokenType::K_PROGRAM));
        output.root = std::make_unique<RootNode>(std::move(root));
        finish(output);
        return output;
    }

    // Parse imports
    while (!mTokens->empty() &&
           mTokens->current().type == TokenType::K_IMPORT) {
        beginStatement();
        const auto before = mTokens->remaining().size();
        if (auto importNode = handleImport()) {
            root.body.push_back(importNode.value());
        }
        if (!mTokens->empty() && mTokens->remaining().size() == before) {
            mTokens->advance();
        }
    }

    // Parse root tokens
    while (!mTokens->empty()) {
        beginStatement();
        const auto before = mTokens->remaining().size();
        switch (mTokens->current().type) {
        case TokenType::K_INSTR: {
            if (auto instr = parseFunction(tokens)) {
                root.body.push_back(std::move(instr.value()));
            }
            break;
        }
        case TokenType::K_ON: {
            if (auto on = parseEvent(tokens)) {
                root.body.push_back(std::move(on.value()));
            }
            break;
        }
        case TokenType::K_VAR: {
            if (auto var = parseVarDeclaration(tokens)) {
                root.body.push_back(std::move(var.value()));
            }
            break;
        }
        case TokenType::K_LIST: {
            if (auto list = parseListDeclaration(tokens)) {
                root.body.push_back(std::move(list.value()));
            }
            break;
        }
        case TokenType::K_RECEIVE: {
            if (auto recv = parseReceiveSocket(tokens)) {
                root.body.push_back(std::move(recv.value()));
            }
            break;
        }
        case TokenType::K_EXPR: {
            if (auto expr = parseCustomExpression(tokens)) {
                root.body.push_back(std::move(expr.value()));
            }
            break;
        }
        default: {
            pushError(ParserError::UnexpectedToken(
                mTokens->current(),
                {TokenType::K_INSTR, TokenType::K_ON, TokenType::K_VAR,
                 TokenType::K_LIST, TokenType::K_EXPR}));
            recoverTo(TokenType::OP_SEMICOLON);
            break;
        }
        }
        if (!mTokens->empty() && mTokens->remaining().size() == before) {
            mTokens->advance();
        }
    }

    output.root = std::make_unique<RootNode>(std::move(root));
    finish(output);
    return output;
}

std::optional<std::string> Parser::handleProgramName() {
    if (!expectToken(TokenType::K_PROGRAM)) {
        return std::nullopt;
    }

    auto name = expectToken(TokenType::IDENT);
    if (!name) {
        return std::nullopt;
    }

    if (!expectToken(TokenType::OP_SEMICOLON)) {
        return std::nullopt;
    }

    return name->value;
}

std::optional<ImportNode> Parser::handleImport() {
    auto importToken = expectToken(TokenType::K_IMPORT);
    if (!importToken) {
        return std::nullopt;
    }

    auto importPath = expectToken(TokenType::STR);
    if (!importPath) {
        return std::nullopt;
    }

    if (!expectToken(TokenType::OP_SEMICOLON)) {
        return std::nullopt;
    }

    ImportNode node;
    node.path = importPath->value;
    node.loc = locationOf(*importToken);
    return node;
}

std::optional<VarAssignment> Parser::parseVarAssignment(TokenList &tokens) {
    mTokens = &tokens;

    auto ident = expectToken(TokenType::IDENT);
    if (!ident) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    VarAssignment node;
    node.identifier = ident->value;
    node.loc = locationOf(*ident);

    // Check for list index: identifier[expr]
    if (!mTokens->empty() && mTokens->current().type == TokenType::OP_BRAC_OP) {
        mTokens->advance();
        auto indexExpr = parseExpression(tokens);
        if (!indexExpr) {
            recoverTo(TokenType::OP_SEMICOLON);
            return std::nullopt;
        }
        if (!expectToken(TokenType::OP_BRAC_CLO)) {
            recoverTo(TokenType::OP_SEMICOLON);
            return std::nullopt;
        }
        node.indexExpr = std::move(indexExpr.value());
    }

    // An identifier followed by "." or "(" in statement position is a
    // call, and a call needs the do keyword: report that instead of
    // complaining about the assignment operator
    if (!mTokens->empty() &&
        (mTokens->current().type == TokenType::OP_DOT ||
         mTokens->current().type == TokenType::OP_PAR_OP)) {
        std::string call = ident->value;
        // Echo the statement back, stopping at its end. The lexer drops
        // the quotes around strings, so they are put back here.
        const int line = mTokens->current().loc.line;
        for (const Token &token : mTokens->remaining()) {
            if (token.loc.line != line ||
                token.type == TokenType::OP_SEMICOLON ||
                token.type == TokenType::OP_CBRAC_CLO) {
                break;
            }
            const bool quoted = token.type == TokenType::STR;
            if (quoted) {
                call += '"';
            }
            call += token.value;
            if (quoted) {
                call += '"';
            }
        }
        pushError(ParserError::MissingDo(*ident, call));
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    // Parse assignment operator
    auto op = expectToken({TokenType::OP_EQUAL, TokenType::OP_PLUS_EQUAL,
                           TokenType::OP_MINUS_EQUAL, TokenType::OP_MULT_EQUAL,
                           TokenType::OP_DIVIDE_EQUAL});
    if (!op) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    switch (op->type) {
    case TokenType::OP_EQUAL:
        node.op = VarAssignment::ASSIGN;
        break;
    case TokenType::OP_PLUS_EQUAL:
        node.op = VarAssignment::PLUS_ASSIGN;
        break;
    case TokenType::OP_MINUS_EQUAL:
        node.op = VarAssignment::MINUS_ASSIGN;
        break;
    case TokenType::OP_MULT_EQUAL:
        node.op = VarAssignment::MULT_ASSIGN;
        break;
    case TokenType::OP_DIVIDE_EQUAL:
        node.op = VarAssignment::DIVIDE_ASSIGN;
        break;
    default:
        break;
    }

    auto value = parseExpression(tokens);
    if (!value) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }
    node.value = std::move(value.value());

    if (!expectToken(TokenType::OP_SEMICOLON)) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    return node;
}

std::optional<DoInstruction>
Parser::parseQualifiedInstruction(TokenList &tokens) {
    mTokens = &tokens;

    auto ident = expectToken(TokenType::IDENT);
    if (!ident) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    if (!expectToken(TokenType::OP_DOT)) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    auto method = expectToken(TokenType::IDENT);
    if (!method) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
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

    DoInstruction instr;
    instr.qualifier = ident->value;
    instr.identifier = method->value;
    instr.identifierLoc = locationOf(*method);
    instr.params = std::move(params.value());
    instr.loc = locationOf(*ident);
    return instr;
}

std::optional<BreakStatement> Parser::parseBreakStatement(TokenList &tokens) {
    mTokens = &tokens;

    auto breakToken = expectToken(TokenType::K_BREAK);
    if (!breakToken) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    if (!expectToken(TokenType::OP_SEMICOLON)) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    return BreakStatement{locationOf(*breakToken)};
}

std::optional<ReceiveSocketNode> Parser::parseReceiveSocket(TokenList &tokens) {
    mTokens = &tokens;

    auto recvToken = expectToken(TokenType::K_RECEIVE);
    if (!recvToken) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }

    ReceiveSocketNode node;
    node.loc = locationOf(*recvToken);

    // Port is a numeric literal
    auto portToken = expectToken(TokenType::NUM);
    if (!portToken) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }
    node.port = portToken->value;

    // Parameters (resolve through Vizzy's `data` list like events)
    auto params = parseParam(tokens, &node.paramLocs);
    if (!params) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }
    node.params = std::move(params.value());

    // Body
    auto body = parseBody(tokens);
    if (!body) {
        recoverTo(TokenType::OP_SEMICOLON);
        return std::nullopt;
    }
    node.body = std::move(body.value());

    return node;
}
}
