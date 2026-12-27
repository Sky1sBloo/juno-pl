module;
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
export module junopl.semantic;

import junopl.parser.nodes;
import junopl.parser.nodes.statements;
import junopl.parser.nodes.expressions;
import junopl.semantic.symbols;
import junopl.diagnostics.diagnostic;
import junopl.common.location;
import junopl.stl;
namespace JunoPL {
export class SemanticAnalyzer {
  public:
    /**
Runs both passes over the program and returns every diagnostic found.
Invariant: analyze() pushes the global scope before anything else, so
declare() and lookup() are only valid while at least that scope exists.
     */
    std::vector<Diagnostic> analyze(const RootNode &root);

    /** The flattened scope tree collected by the last analyze() call. */
    const std::vector<Scope> &scopes() const { return mScopes; }

    /**
    Returns the symbols visible at a source position for completion:
    finds the innermost scope containing (file, line, col), walks its parent
    chain, and collects symbols. Hoisted top-level symbols are always visible;
    local declarations declared after the cursor in the same file are hidden.
    Inner declarations shadow outer ones.
     */
    std::unordered_map<std::string, Symbol>
    symbolsAtPosition(int file, int line, int col) const;

  private:
    // Recursive walk
    void visitBody(const Body &body);
    void visitStatement(const Statements &stmt);
    void visitExpression(const Expression &expr);

    // Scope tree
    void pushScope(const SourceRange &range);
    void popScope();

    // For handling diagnostics for callers
    std::optional<Symbol> lookup(const std::string &name) const;

    // For handling diagnostics automatically
    bool expect(const std::string &name, const SourceLocation &source);
    // For stl functions
    bool expectQualified(const std::string &qualifier,
                         const std::string &identifier, std::size_t argCount,
                         JunoSTL::Operations op, const SourceLocation &source);
    bool declare(Symbol symbol);

    // Scope range helpers
    static SourceRange makeRange(const SourceLocation &start,
                                 const SourceLocation &end = {});
    static void includeLocation(SourceLocation &latest,
                                const SourceLocation &candidate);
    static SourceLocation expressionEnd(const Expression &expr);
    static SourceLocation rootEnd(const RootNode &root);

    // Position query helpers
    static bool rangeContains(const SourceRange &range, int file, int line,
                              int col);
    static bool declaredAfterCursor(const SourceLocation &loc, int line,
                                    int col);
    int scopeDepth(int index) const;

    std::vector<Scope> mScopes;
    int mCurrentScope{-1};
    std::vector<Diagnostic> mDiagnostics;
    int mLoopDepth{0};
};
}
