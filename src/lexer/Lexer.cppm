module;
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

export module junopl.lexer;
import junopl.lexer.tokens;
import junopl.lexer.statehandler;
import junopl.lexer.error;

export namespace JunoPL {

class Lexer {
  public:
    struct Output {
        TokenList tokens;
        std::vector<LexerError> errors;
    };

  public:
    Lexer();
    Output tokenize(std::string_view source, int fileId = -1);
    void reset();

  private:
    /**
    Saves the token to @param output with half-open byte columns
    [mColStart, endCol).
     */
    void saveToken(TokenType type, Output &output, int endCol);
    void saveComment(Comment::Kind kind, bool docSyntax, bool standalone,
                     bool atEof, std::size_t pos, std::string_view source,
                     Output &output);

  private:
    LexerStateHandler mStateHandler;

    int mFileId = -1;
    int mLine;
    int mCol;
    int mColStart;
    std::string mLexeme;

    std::size_t mCommentStartPos{0};
    int mCommentStartLine{0};
    int mCommentStartCol{0};
    bool mCommentActive{false};
    bool mCommentStandalone{false};
    bool mLineHasNonWhitespace{false};
    std::size_t mLineFirstNonWhitespace{0};
};
}
