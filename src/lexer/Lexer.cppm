module;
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
    Saves the token to @param output
     */
    void saveToken(TokenType type, Output &output);

  private:
    LexerStateHandler mStateHandler;

    int mFileId = -1;
    int mLine;
    int mCol;
    int mColStart;
    std::string mLexeme;
};
}
