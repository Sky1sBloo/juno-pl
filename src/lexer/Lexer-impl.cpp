module;
#include <cctype>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
module junopl.lexer;
import junopl.lexer.tokens;
import junopl.lexer.tokens.identifier;
import junopl.common.location;

namespace JunoPL {
Lexer::Lexer() : mStateHandler(), mLine(0), mCol(0), mColStart(0), mLexeme() {}

Lexer::Output Lexer::tokenize(std::string_view source, int fileId) {
    using StateResult = LexerStateHandler::Result;
    using StateAction = StateResult::Action;

    Output output;
    mFileId = fileId;
    mStateHandler.setFileId(fileId);

    reset();
    if (source.empty()) {
        return output;
    }
    std::size_t pos = 0;
    while (pos < source.size()) {
        const char c = source[pos];
        if (!std::isspace(static_cast<unsigned char>(c)) &&
            !mLineHasNonWhitespace) {
            mLineHasNonWhitespace = true;
            mLineFirstNonWhitespace = pos;
        }
        if (mLexeme.empty() && !mStateHandler.inCommentState()) {
            mColStart = mCol;
        }
        StateResult result = mStateHandler.handle(c, mLine, mCol);

        switch (result.action) {
        case StateAction::BEGIN_COMMENT:
            mCommentStartPos = pos > 0 ? pos - 1 : pos;
            mCommentStartLine = mLine;
            mCommentStartCol = mColStart;
            mCommentStandalone =
                !mLineHasNonWhitespace ||
                mLineFirstNonWhitespace == mCommentStartPos;
            mCommentActive = true;
            mLexeme.clear();
            break;
        case StateAction::END_COMMENT:
            if (mCommentActive) {
                saveComment(result.commentKind, result.isDoc,
                            mCommentStandalone, false, pos, source, output);
                mCommentActive = false;
            }
            break;
        case StateAction::CONTINUE:
            mLexeme.push_back(c);
            break;
        case StateAction::IGNORE:
            if (mStateHandler.inCommentState() && !mLexeme.empty()) {
                mLexeme.clear();
            }
            break;
        case StateAction::REPLAY:
            continue;
        case StateAction::SAVE_TOKEN:
            mLexeme.push_back(c);
            saveToken(result.type, output, mCol + 1);
            break;
        case StateAction::SAVE_REPLAY:
            saveToken(result.type, output, mCol);
            continue;
        case StateAction::SAVE_IGNORE:
            saveToken(result.type, output, mCol);
            break;
        case StateAction::INFER_TOKEN:
            mLexeme.push_back(c);
            saveToken(inferToken(mLexeme), output, mCol + 1);
            break;
        case StateAction::INFER_TOKEN_REPLAY:
            saveToken(inferToken(mLexeme), output, mCol);
            continue;
        case StateAction::ERROR:
            if (!result.error.has_value()) {
                throw std::runtime_error(
                    "Lexer state action returns error but no error object has "
                    "been intiailized");
            }
            mStateHandler.reset();
            output.errors.push_back(result.error.value());
            saveToken(result.type, output, mCol);
            break;
        }

        mCol++;
        if (c == '\n') {
            mLine++;
            mCol = 0;
            mLineHasNonWhitespace = false;
            mLineFirstNonWhitespace = 0;
        }
        pos++;
    }
    if (mLexeme.empty() && !mStateHandler.inCommentState() && !mCommentActive) {
        return output;
    }
    auto result = mStateHandler.handleEOF();
    switch (result.action) {
    case StateAction::CONTINUE:
        output.errors.push_back(
            LexerError{mFileId, LexerError::Type::UnclosedToken, mLine, mCol,
                       "Unclosed token on EOF"});
        break;
    case StateAction::END_COMMENT:
        if (mCommentActive) {
            saveComment(result.commentKind, result.isDoc, mCommentStandalone,
                        true, pos, source, output);
            mCommentActive = false;
        }
        break;
    case StateAction::ERROR:
        if (!result.error.has_value()) {
            throw std::runtime_error(
                "Lexer state action returns error but no error object has "
                "been intiailized");
        }
        output.errors.push_back(result.error.value());
        break;
    case StateAction::SAVE_TOKEN:
    case StateAction::SAVE_REPLAY:
        saveToken(result.type, output, mCol);
        break;
    default:
        break;
    }

    return output;
}

void Lexer::reset() {
    mStateHandler.reset();
    mCol = 0;
    mColStart = 0;
    mLine = 0;
    mLexeme.clear();
    mCommentStartPos = 0;
    mCommentStartLine = 0;
    mCommentStartCol = 0;
    mCommentActive = false;
    mCommentStandalone = false;
    mLineHasNonWhitespace = false;
    mLineFirstNonWhitespace = 0;
}

void Lexer::saveToken(TokenType type, Output &output, int endCol) {
    auto keywordToken = getKeyword(mLexeme);
    TokenType tokenType = keywordToken.value_or(type);
    output.tokens.emplace_back(Token{
        tokenType, mLexeme, SourceLocation{mLine, mColStart, endCol, mFileId}});
    mColStart = mCol;
    mStateHandler.reset();
    mLexeme.clear();
}

void Lexer::saveComment(Comment::Kind kind, bool docSyntax, bool standalone,
                        bool atEof, std::size_t pos, std::string_view source,
                        Output &output) {
    const std::size_t markerLength = docSyntax ? 3 : 2;
    const std::size_t contentStart = mCommentStartPos + markerLength;
    std::size_t contentEnd = pos;
    if (kind == Comment::Kind::BLOCK) {
        contentEnd = atEof ? pos : (pos > 0 ? pos - 1 : contentStart);
    }
    if (contentEnd < contentStart) {
        contentEnd = contentStart;
    }
    if (contentEnd > source.size()) {
        contentEnd = source.size();
    }

    std::string text;
    if (contentStart <= source.size() && contentEnd > contentStart) {
        text = std::string(source.substr(contentStart, contentEnd - contentStart));
    }

    const int endCol =
        (kind == Comment::Kind::BLOCK && !atEof) ? mCol + 1 : mCol;
    SourceLocation start{mCommentStartLine, mCommentStartCol, mCommentStartCol,
                         mFileId};
    SourceLocation end{mLine, endCol, endCol, mFileId};

    Comment comment;
    comment.kind = kind;
    comment.isDoc = docSyntax && standalone;
    comment.text = std::move(text);
    comment.locRange = SourceRange{mFileId, start, end};
    output.tokens.pushComment(std::move(comment));
}
}