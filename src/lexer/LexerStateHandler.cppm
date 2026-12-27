module;
#include <optional>
export module junopl.lexer.statehandler;
import junopl.lexer.error;
import junopl.lexer.tokens;

namespace JunoPL {
export class LexerStateHandler {
  public:
    struct Result {
        enum class Action {
            CONTINUE,    // Add character to lexeme then continue
            IGNORE,      // Ignore character then continue
            REPLAY,      // Handle the character again (usually for handling in
                         // different state)
            SAVE_TOKEN,  // Add to lexeme and save token
            SAVE_REPLAY, // Save token (without this character) then replay this
                         // character
            SAVE_IGNORE, // Save token then ignore this character
            INFER_TOKEN, // Similar to SAVE_TOKEN but infers token type
            INFER_TOKEN_REPLAY, // Similar to SAVE_REPLAY but infers token type
            BEGIN_COMMENT, // A comment has started
            END_COMMENT,   // A comment has ended
            ERROR
        };
        Action action;
        TokenType type = TokenType::UNKNOWN;
        Comment::Kind commentKind = Comment::Kind::LINE;
        bool isDoc = false;
        std::optional<LexerError> error;

        static Result Continue();
        static Result Ignore();
        static Result Replay();
        static Result Save(TokenType type);
        static Result SaveReplay(TokenType type);
        static Result SaveIgnore(TokenType type);
        static Result InferToken();
        static Result InferTokenReplay();
        static Result BeginComment();
        static Result EndComment(Comment::Kind kind, bool isDoc);
        static Result Error(const LexerError &error);

      private:
        Result(Action action, TokenType type);
        Result(LexerError error);
    };

  public:
    LexerStateHandler();

    void reset();

    /** File identity stamped onto errors produced by this handler. */
    void setFileId(int fileId);

    /**
    Handles specific character c and moves to a specific state.
    @returns LexerError if invalid character based on state
     */
    Result handle(char c, int line, int col);

    /**
    Call this when we reach EOF.
     */
    Result handleEOF();

    bool inCommentState() const;

  private:
    enum class States {
        START,
        IDENT,
        NUMBER,
        DECIMAL,
        STRING,
        STRING_ESCAPE,
        OPERATION,
        EXPECT_EQ,
        LINE_COMMENT_START,
        LINE_COMMENT,
        LINE_DOC_COMMENT,  // each line of doc comment is its own comment
        BLOCK_COMMENT_OPEN,
        BLOCK_COMMENT_DOC_CHECK,
        BLOCK_COMMENT,
        BLOCK_COMMENT_STAR,
        BLOCK_COMMENT_DOC,
        BLOCK_COMMENT_DOC_STAR,
        UNKNOWN
    };
    States mState;
    int mLine;
    int mCol;
    int mFileId = -1;
    bool isCharEOF; // used for eof cases
    Result createErrorResult(char c);

    Result handleStartState(char c);
    Result handleIdentState(char c);
    Result handleDecimalState(char c);
    Result handleStringState(char c);
    Result handleStringEscapeState(char c);
    Result handleOperationState(char c);
    Result handleExpectEqState(char c);
    Result handleNumberState(char c);
    Result handleLineCommentStartState(char c);
    Result handleLineCommentState(char c);
    Result handleLineDocCommentState(char c);
    Result handleBlockCommentOpenState(char c);
    Result handleBlockCommentDocCheckState(char c);
    Result handleBlockCommentState(char c);
    Result handleBlockCommentStarState(char c);
    Result handleBlockCommentDocState(char c);
    Result handleBlockCommentDocStarState(char c);
    Result handleUnknownState(char c);

    bool isOpSymbol(char c);
};
}