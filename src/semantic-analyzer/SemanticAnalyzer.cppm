module;
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
export module junopl.semantic;

import junopl.parser.nodes;
import junopl.parser.nodes.statements;
import junopl.parser.nodes.expressions;
export import junopl.semantic.symbols;
import junopl.diagnostics.diagnostic;
import junopl.diagnostics.sourcefile;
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

    /**
    Same as analyze(root), but also associates each file id with its file name
    using the module loader's file table so symbols carry fileName metadata.
     */
    std::vector<Diagnostic>
    analyze(const RootNode &root, const std::vector<SourceFile> &files);

    /**
    Clears all collected state so the analyzer can be reused for a fresh
    request.
     */
    void reset();

    /**
    Collects the scope tree and symbols without validating uses or producing
    diagnostics. Use this for completion/hover/signature queries.
     */
    void collect(const RootNode &root);
    void collect(const RootNode &root, const std::vector<SourceFile> &files);

    /**
    Rebuilds the scope tree and runs the use-validation checks, returning all
    diagnostics. Equivalent to analyze(); useful when collect() and validation
    are requested separately.
     */
    std::vector<Diagnostic> validate(const RootNode &root);
    std::vector<Diagnostic>
    validate(const RootNode &root, const std::vector<SourceFile> &files);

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

    // Shared traversal; validates uses and emits diagnostics when requested.
    void run(const RootNode &root, const std::vector<SourceFile> &files,
             bool validateUses);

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
                         FunctionInfo::Operations op,
                         const SourceLocation &source);
    bool declare(Symbol symbol);

    // Scope range helpers
    // Builds a source range in the file of `start`, falling back to `end`'s
    // file when `start` has no file id.
    static SourceRange makeRange(const SourceLocation &start,
                                 const SourceLocation &end = {});
    // Advances `latest` to `candidate` if `candidate` appears later in source
    // order (larger line, then larger ending column).
    static void includeLocation(SourceLocation &latest,
                                const SourceLocation &candidate);
    // Returns the farthest source location covered by `expr`, combining the
    // expression's own location with the locations of all nested subexpressions.
    static SourceLocation expressionEnd(const Expression &expr);
    // Returns the farthest source location covered by the root program, used as
    // the end of the global scope's range.
    static SourceLocation rootEnd(const RootNode &root);

    // Position query helpers
    // Returns whether `position` lies within `range` (inclusive of endpoints).
    static bool rangeContains(const SourceRange &range, int file, int line,
                              int col);
    // Returns true when `loc` is declared after the cursor position.
    static bool declaredAfterCursor(const SourceLocation &loc, int line,
                                    int col);
    // Returns the nesting depth of the scope at `index`.
    int scopeDepth(int index) const;

    std::vector<Scope> mScopes;
    int mCurrentScope{-1};
    std::vector<Diagnostic> mDiagnostics;
    std::vector<std::string> mFileNames;
    int mLoopDepth{0};
    bool mValidateUses{false};
};
}
