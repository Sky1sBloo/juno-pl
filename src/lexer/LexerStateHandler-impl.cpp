module;
#include <cctype>
#include <string>
module junopl.lexer.statehandler;
import junopl.lexer.tokens.identifier;

namespace JunoPL {

LexerStateHandler::LexerStateHandler()
    : mState(States::START), mLine(0), mCol(0), isCharEOF(false) {}

void LexerStateHandler::reset() { mState = States::START; }

void LexerStateHandler::setFileId(int fileId) { mFileId = fileId; }

LexerStateHandler::Result LexerStateHandler::handle(char c, int line, int col) {
    mLine = line;
    mCol = col;

    switch (mState) {
    case States::START:
        return handleStartState(c);
    case States::IDENT:
        return handleIdentState(c);
    case States::NUMBER:
        return handleNumberState(c);
    case States::LINE_COMMENT_START:
        return handleLineCommentStartState(c);
    case States::LINE_COMMENT:
        return handleLineCommentState(c);
    case States::LINE_DOC_COMMENT:
        return handleLineDocCommentState(c);
    case States::BLOCK_COMMENT_OPEN:
        return handleBlockCommentOpenState(c);
    case States::BLOCK_COMMENT_DOC_CHECK:
        return handleBlockCommentDocCheckState(c);
    case States::BLOCK_COMMENT:
        return handleBlockCommentState(c);
    case States::BLOCK_COMMENT_STAR:
        return handleBlockCommentStarState(c);
    case States::BLOCK_COMMENT_DOC:
        return handleBlockCommentDocState(c);
    case States::BLOCK_COMMENT_DOC_STAR:
        return handleBlockCommentDocStarState(c);
    case States::DECIMAL:
        return handleDecimalState(c);
    case States::STRING:
        return handleStringState(c);
    case States::STRING_ESCAPE:
        return handleStringEscapeState(c);
    case States::OPERATION:
        return handleOperationState(c);
    case States::EXPECT_EQ:
        return handleExpectEqState(c);
    case States::UNKNOWN:
        return handleUnknownState(c);
    }
}

LexerStateHandler::Result LexerStateHandler::handleEOF() {
    isCharEOF = true;
    switch (mState) {
    case States::LINE_DOC_COMMENT:
        reset();
        return Result::EndComment(Comment::Kind::LINE, true);
    case States::LINE_COMMENT:
    case States::LINE_COMMENT_START:
        reset();
        return Result::EndComment(Comment::Kind::LINE, false);
    case States::BLOCK_COMMENT_OPEN:
    case States::BLOCK_COMMENT_DOC_CHECK:
    case States::BLOCK_COMMENT:
    case States::BLOCK_COMMENT_STAR:
    case States::BLOCK_COMMENT_DOC:
    case States::BLOCK_COMMENT_DOC_STAR:
        reset();
        return Result::EndComment(Comment::Kind::BLOCK, false);
    default:
        return handle(' ', -1, -1);
    }
}

LexerStateHandler::Result LexerStateHandler::createErrorResult(char c) {
    mState = States::UNKNOWN;
    return Result::Error(LexerError{mFileId, LexerError::Type::InvalidCharacter,
                                    mLine, mCol,
                                    "Invalid character: " + std::string{c}});
}

LexerStateHandler::Result LexerStateHandler::handleStartState(char c) {
    if (std::isalpha(c) || c == '_') {
        mState = States::IDENT;
        return Result::Continue();
    }
    if (std::isdigit(c)) {
        mState = States::NUMBER;
        return Result::Continue();
    }
    if (c == '"') {
        mState = States::STRING;
        return Result::Ignore();
    }
    if (isOpSymbol(c)) {
        mState = States::OPERATION;
        return Result::Replay();
    }
    if (std::isspace(c)) {
        return Result::Ignore();
    }
    return createErrorResult(c);
}

LexerStateHandler::Result LexerStateHandler::handleIdentState(char c) {
    if (std::isalnum(c) || c == '_') {
        return Result::Continue();
    }

    if (std::isspace(c) || isOpSymbol(c)) {
        return Result::SaveReplay(TokenType::IDENT);
    }
    return createErrorResult(c);
}

LexerStateHandler::Result LexerStateHandler::handleNumberState(char c) {
    if (std::isdigit(c)) {
        return Result::Continue();
    }
    if (c == '.') {
        mState = States::DECIMAL;
        return Result::Continue();
    }
    if (std::isspace(c) || isOpSymbol(c)) {
        return Result::SaveReplay(TokenType::NUM);
    }
    return createErrorResult(c);
}

LexerStateHandler::Result
LexerStateHandler::handleLineCommentStartState(char c) {
    if (c == '/') {
        mState = States::LINE_DOC_COMMENT;
        return Result::Ignore();
    }
    if (c == '\n') {
        reset();
        return Result::EndComment(Comment::Kind::LINE, false);
    }
    mState = States::LINE_COMMENT;
    return Result::Ignore();
}

LexerStateHandler::Result LexerStateHandler::handleLineCommentState(char c) {
    if (c == '\n') {
        reset();
        return Result::EndComment(Comment::Kind::LINE, false);
    }
    return Result::Ignore();
}

LexerStateHandler::Result LexerStateHandler::handleLineDocCommentState(char c) {
    if (c == '\n') {
        reset();
        return Result::EndComment(Comment::Kind::LINE, true);
    }
    return Result::Ignore();
}

LexerStateHandler::Result LexerStateHandler::handleBlockCommentOpenState(
    char c) {
    if (c == '*') {
        mState = States::BLOCK_COMMENT_DOC_CHECK;
        return Result::Ignore();
    }
    mState = States::BLOCK_COMMENT;
    return Result::Ignore();
}

LexerStateHandler::Result
LexerStateHandler::handleBlockCommentDocCheckState(char c) {
    if (c == '/') {
        // "/**/" is an empty normal block comment, not documentation.
        reset();
        return Result::EndComment(Comment::Kind::BLOCK, false);
    }
    if (c == '*') {
        mState = States::BLOCK_COMMENT_DOC_STAR;
        return Result::Ignore();
    }
    mState = States::BLOCK_COMMENT_DOC;
    return Result::Ignore();
}

LexerStateHandler::Result LexerStateHandler::handleBlockCommentState(char c) {
    if (c == '*') {
        mState = States::BLOCK_COMMENT_STAR;
        return Result::Ignore();
    }
    return Result::Ignore();
}

LexerStateHandler::Result LexerStateHandler::handleBlockCommentStarState(
    char c) {
    if (c == '/') {
        reset();
        return Result::EndComment(Comment::Kind::BLOCK, false);
    }
    if (c == '*') {
        return Result::Ignore();
    }
    mState = States::BLOCK_COMMENT;
    return Result::Ignore();
}

LexerStateHandler::Result LexerStateHandler::handleBlockCommentDocState(
    char c) {
    if (c == '*') {
        mState = States::BLOCK_COMMENT_DOC_STAR;
        return Result::Ignore();
    }
    return Result::Ignore();
}

LexerStateHandler::Result
LexerStateHandler::handleBlockCommentDocStarState(char c) {
    if (c == '/') {
        reset();
        return Result::EndComment(Comment::Kind::BLOCK, true);
    }
    if (c == '*') {
        return Result::Ignore();
    }
    mState = States::BLOCK_COMMENT_DOC;
    return Result::Ignore();
}

LexerStateHandler::Result LexerStateHandler::handleDecimalState(char c) {
    if (std::isdigit(c)) {
        return Result::Continue();
    }

    if (std::isspace(c) || isOpSymbol(c)) {
        return Result::SaveReplay(TokenType::NUM);
    }
    return createErrorResult(c);
}

LexerStateHandler::Result LexerStateHandler::handleStringState(char c) {
    if (c == '\\') {
        mState = States::STRING_ESCAPE;
        return Result::Continue();
    }
    if (c == '"') {
        return Result::SaveIgnore(TokenType::STR);
    }
    return Result::Continue();
}

LexerStateHandler::Result LexerStateHandler::handleStringEscapeState(char c) {
    // current allows all escape characters
    mState = States::STRING;
    return Result::Continue();
}
LexerStateHandler::Result LexerStateHandler::handleOperationState(char c) {
    switch (c) {
    case '+':
    case '-':
    case '*':
    case '/':
    case '=':
    case '<':
    case '>':
    case '!':
        mState = States::EXPECT_EQ;
        return Result::Continue();
    case '(':
        return Result::Save(TokenType::OP_PAR_OP);
    case ')':
        return Result::Save(TokenType::OP_PAR_CLO);
    case '[':
        return Result::Save(TokenType::OP_BRAC_OP);
    case ']':
        return Result::Save(TokenType::OP_BRAC_CLO);
    case '{':
        return Result::Save(TokenType::OP_CBRAC_OP);
    case '}':
        return Result::Save(TokenType::OP_CBRAC_CLO);
    case ';':
        return Result::Save(TokenType::OP_SEMICOLON);
    case '%':
        return Result::Save(TokenType::OP_MOD);
    case '.':
        return Result::Save(TokenType::OP_DOT);
    case ':':
        return Result::Save(TokenType::OP_COLON);
    case ',':
        return Result::Save(TokenType::OP_COMMA);
    case '?':
        return Result::Save(TokenType::OP_QUESTION);
    }
    return createErrorResult(c);
}

LexerStateHandler::Result LexerStateHandler::handleExpectEqState(char c) {
    if (c == '=') {
        return Result::InferToken();
    }
    if (c == '/') {
        mState = States::LINE_COMMENT_START;
        return Result::BeginComment();
    }
    if (c == '*') {
        mState = States::BLOCK_COMMENT_OPEN;
        return Result::BeginComment();
    }
    return Result::InferTokenReplay();
}

LexerStateHandler::Result LexerStateHandler::handleUnknownState(char c) {
    // continue until next viable token
    if (std::isspace(c)) {
        reset();
    }
    return Result::Continue();
}

bool LexerStateHandler::isOpSymbol(char c) {
    switch (c) {
    case '+':
    case '-':
    case '*':
    case '/':
    case '=':
    case '(':
    case ')':
    case '[':
    case ']':
    case '{':
    case '}':
    case ';':
    case '<':
    case '>':
    case '!':
    case '%':
    case '.':
    case ':':
    case '?':
    case ',':
        return true;
    }
    return false;
}

bool LexerStateHandler::inCommentState() const {
    switch (mState) {
    case States::LINE_COMMENT_START:
    case States::LINE_COMMENT:
    case States::LINE_DOC_COMMENT:
    case States::BLOCK_COMMENT_OPEN:
    case States::BLOCK_COMMENT_DOC_CHECK:
    case States::BLOCK_COMMENT:
    case States::BLOCK_COMMENT_STAR:
    case States::BLOCK_COMMENT_DOC:
    case States::BLOCK_COMMENT_DOC_STAR:
        return true;
    default:
        return false;
    }
}

}