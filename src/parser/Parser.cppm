module;
#include <memory>
#include <optional>
#include <string>
#include <vector>
export module junopl.parser;
import junopl.lexer.tokens;
import junopl.common.location;
import junopl.parser.nodes;
import junopl.parser.nodes.statements;
import junopl.parser.nodes.expressions;
import junopl.parser.error;

namespace JunoPL {
export class Parser {
  public:
    struct Output {
        std::unique_ptr<RootNode> root;
        std::vector<ParserError> errors;
    };

  public:
    Output parse(TokenList &tokens, int fileId = -1);

    // Individual parse methods (public for testing and free function wrappers)
    std::optional<FunctionNode> parseFunction(TokenList &tokens);
    std::optional<CustomExpression> parseCustomExpression(TokenList &tokens);
    std::optional<EventNode> parseEvent(TokenList &tokens);
    std::optional<VarDeclaration> parseVarDeclaration(TokenList &tokens);
    std::optional<VarAssignment> parseVarAssignment(TokenList &tokens);
    std::optional<DoInstruction> parseQualifiedInstruction(TokenList &tokens);
    std::optional<ReceiveSocketNode> parseReceiveSocket(TokenList &tokens);
    std::optional<ListDeclaration> parseListDeclaration(TokenList &tokens);
    std::optional<DoInstruction> parseDoInstruction(TokenList &tokens);
    std::optional<BreakStatement> parseBreakStatement(TokenList &tokens);
    std::optional<ConditionalStatement>
    parseConditionalStatement(TokenList &tokens);
    std::optional<RepeatLoop> parseRepeatLoop(TokenList &tokens);
    std::optional<WhileLoop> parseWhileLoop(TokenList &tokens);
    std::optional<ForLoop> parseForLoop(TokenList &tokens);
    std::optional<EmitEvent> parseEmitEvent(TokenList &tokens);
    std::optional<std::vector<std::string>>
    parseParam(TokenList &tokens,
               std::vector<SourceLocation> *locations = nullptr);
    std::optional<std::vector<ExpressionHandle>>
    parseParamExpr(TokenList &tokens);
    std::optional<Body> parseBody(TokenList &tokens);
    std::optional<ExpressionHandle> parseExpression(TokenList &tokens);

  private:
    TokenList *mTokens{nullptr};
    std::vector<ParserError> mErrors;
    int mFileId{-1};
    bool mStatementHasError{false};

    std::optional<Token> expectToken(TokenType expectedType,
                                     bool advance = true);
    std::optional<Token>
    expectToken(std::initializer_list<TokenType> expectedTypes,
                bool advance = true);
    static SourceLocation locationOf(const Token &token);

    /**
    Helper function for linking comments for a specific AST node. 
    @param location Location of the ast node to be based on
     */
    std::string linkCommentForNode(SourceLocation location);

    void recoverTo(TokenType stopType);
    void recoverTo(std::initializer_list<TokenType> stopTypes);
    // keywords reliably mark the first statement or top level
    // for recoverTo to not skip next statement
    static bool isStatementSyncKeyword(TokenType tokenType);

    void pushError(ParserError error);
    void beginStatement();

    std::optional<std::string> handleProgramName();
    std::optional<ImportNode> handleImport();

    // Internal recursive helpers (use mTokens directly)
    std::optional<ExpressionHandle> parsePrimaryExpression();
    std::optional<ExpressionHandle> parseUnaryExpression();
    std::optional<ExpressionHandle>
    parseBinaryExpression(int minimumPrecedence = 0);
    std::optional<ExpressionHandle> parseTernaryExpression();
};
}
