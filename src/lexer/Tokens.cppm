module;
#include <span>
#include <string>
#include <utility>
#include <vector>
export module junopl.lexer.tokens;
import junopl.common.location;

namespace JunoPL {
export enum class TokenType {
    IDENT,
    NUM,
    STR,
    TRUE,
    FALSE,
    K_PROGRAM,
    K_IMPORT,
    K_AND,
    K_OR,
    K_NOT,
    K_IF,
    K_ELIF,
    K_ELSE,
    K_FOR,
    K_FROM,
    K_TO,
    K_BY,
    K_REPEAT,
    K_WHILE,
    K_BREAK,
    K_INSTR,
    K_DO,
    K_ON,
    K_EMIT,
    K_CRAFT,
    K_NEARBY,
    K_SCRIPT,
    K_EXPR,
    K_VAR,
    K_LIST,
    K_INLINE,
    K_RECEIVE,
    OP_SEMICOLON,
    OP_COMMA,
    OP_PLUS,
    OP_MINUS,
    OP_MULT,
    OP_DIVIDE,
    OP_EQUAL,
    OP_PLUS_EQUAL,
    OP_MINUS_EQUAL,
    OP_MULT_EQUAL,
    OP_DIVIDE_EQUAL,
    OP_PAR_OP,
    OP_PAR_CLO,
    OP_BRAC_OP,
    OP_BRAC_CLO,
    OP_CBRAC_OP,
    OP_CBRAC_CLO,
    OP_MOD,
    OP_DOT,
    OP_COLON,
    OP_COMP_EQ,
    OP_COMP_NOT_EQ,
    OP_COMP_GREATER,
    OP_COMP_LESS,
    OP_COMP_GREATER_EQ,
    OP_COMP_LESS_EQ,
    OP_QUESTION,
    END_OF_FILE,
    UNKNOWN,
};
export struct Token {
    TokenType type;
    std::string value;
    SourceLocation loc;

    Token(TokenType type, const std::string &value = "",
          const SourceLocation &loc = {})
        : type(type), value(value), loc(loc) {}

    static const Token &eof() {
        static const Token eofToken{TokenType::END_OF_FILE, ""};
        return eofToken;
    }
};

export struct Comment {
    enum class Kind { LINE, BLOCK };

    Kind kind;
    bool isDoc;
    std::string text;
    SourceRange locRange;
};

/**
Class for handling multiple tokens for the parser
Additionally contains comments for docs attachment to functions
 */
export class TokenList {
  private:
    std::vector<Token> mTokens;
    std::vector<Comment> mComments;
    std::vector<bool> mClaimedComments;
    std::size_t idx{0};

  public:
    // Tokens
    void push_back(const Token &token) { mTokens.push_back(token); }
    template <typename... Args> Token &emplace_back(Args &&...args) {
        return mTokens.emplace_back(std::forward<Args>(args)...);
    }

    [[nodiscard]]
    const Token &at(std::size_t pos) const {
        return mTokens.at(pos);
    }

    [[nodiscard]]
    const Token &current() const {
        return empty() ? Token::eof() : mTokens[idx];
    }
    std::span<const Token> remaining() const {
        return {mTokens.begin() + idx, mTokens.end()};
    }
    void advance() { idx += idx < mTokens.size(); }

    [[nodiscard]]
    bool empty() const {
        return idx >= mTokens.size();
    }
    [[nodiscard]]
    std::size_t size() const {
        return mTokens.size();
    }

    // Comments
    void pushComment(Comment comment) {
        mComments.push_back(std::move(comment));
        mClaimedComments.push_back(false);
    }

    [[nodiscard]]
    std::span<const Comment> comments() const {
        return {mComments.data(), mComments.size()};
    }

    [[nodiscard]]
    const Comment &commentsAt(std::size_t pos) const {
        return mComments.at(pos);
    }

    bool claimComment(std::size_t pos) {
        if (pos >= mComments.size() || mClaimedComments[pos]) {
            return false;
        }
        mClaimedComments[pos] = true;
        return true;
    }

    [[nodiscard]]
    bool isCommentClaimed(std::size_t pos) const {
        return pos < mClaimedComments.size() && mClaimedComments[pos];
    }
};

}
