module;
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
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
    std::vector<Diagnostic> analyze(const RootNode &root, bool socketsMod);

    /**
    Same as analyze(root), but also associates each file id with its file name
    using the module loader's file table so symbols carry fileName metadata.
     */
    std::vector<Diagnostic>
    analyze(const RootNode &root, const std::vector<SourceFile> &files);
    std::vector<Diagnostic>
    analyze(const RootNode &root, const std::vector<SourceFile> &files,
            bool socketsMod);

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
    void collect(const RootNode &root, bool socketsMod);
    void collect(const RootNode &root, const std::vector<SourceFile> &files);
    void collect(const RootNode &root, const std::vector<SourceFile> &files,
                 bool socketsMod);

    /**
    Rebuilds the scope tree and runs the use-validation checks, returning all
    diagnostics. Equivalent to analyze(); useful when collect() and validation
    are requested separately.
     */
    std::vector<Diagnostic> validate(const RootNode &root);
    std::vector<Diagnostic> validate(const RootNode &root, bool socketsMod);
    std::vector<Diagnostic>
    validate(const RootNode &root, const std::vector<SourceFile> &files);
    std::vector<Diagnostic>
    validate(const RootNode &root, const std::vector<SourceFile> &files,
             bool socketsMod);

    /**
    True when the qualifier can be used with the socketsMod setting from the
    last analysis run. Used by completion to hide Socket.* when disabled.
     */
    bool isQualifierAvailable(const std::string &qualifier) const;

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

    /**
    Every identifier occurrence collected by the last analyze()/collect()
    call, in source order (declarations and uses). Unresolved uses are kept
    with no symbol/stdlib target so diagnostics or editor features can inspect
    them without rebuilding the scope tree.
     */
    const std::vector<Reference> &references() const { return mReferences; }

    /**
    Resolves the exact identifier token under (file, line, col), whether it
    is a declaration or a use. Returns std::nullopt when the cursor is not on
    a collected identifier. For qualified calls the returned Reference carries
    the standard-library FunctionInfo instead of a user Symbol.
     */
    std::optional<Reference> resolveAtPosition(int file, int line,
                                               int col) const;

  private:
    // Recursive walk
    void visitBody(const Body &body);
    void visitStatement(const Statements &stmt);
    void visitExpression(const Expression &expr);

    // Shared traversal; validates uses and emits diagnostics when requested.
    void run(const RootNode &root, const std::vector<SourceFile> &files,
             bool validateUses, bool socketsMod);

    // Adds a built-in symbol to the current scope without a declaration
    // reference, since it has no identifier token in the source.
    void declareBuiltinList(const std::string &name,
                            const SourceLocation &declaredAt,
                            const std::string &docs);

    // Scope tree
    void pushScope(const SourceRange &range);
    void popScope();

    // For handling diagnostics for callers
    std::optional<Symbol> lookup(const std::string &name) const;
    std::optional<std::pair<int, Symbol>>
    resolveName(const std::string &name) const;

    // Record a use (resolved or not) and return the resolved symbol, if any.
    std::optional<Symbol>
    recordUse(const std::string &name, const SourceLocation &loc,
              ReferenceKind kind);
    void recordQualifiedUse(const std::string &qualifier,
                            const std::string &identifier,
                            const SourceLocation &loc, ReferenceKind kind,
                            std::optional<FunctionInfo> function);
    void recordDeclaration(int scopeIndex, const Symbol &symbol);

    // For handling diagnostics automatically
    bool expect(const std::string &name, const SourceLocation &source,
                ReferenceKind kind = ReferenceKind::Value);
    // Validates an unqualified callable's symbol kind and arity.
    bool expectCallable(const std::string &name, std::size_t argCount,
                        Symbol::Kind expectedKind,
                        const char *expectedKindDescription,
                        const SourceLocation &source, ReferenceKind kind);
    // Validates that an indexed target resolves to a list symbol.
    bool expectList(const std::string &name, const SourceLocation &source,
                    ReferenceKind kind);
    // For stl functions
    bool expectQualified(const std::string &qualifier,
                         const std::string &identifier, std::size_t argCount,
                         FunctionInfo::Operations op,
                         const SourceLocation &source,
                         const SourceLocation &identifierLoc = {});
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
    // Returns true when the cursor is on the identifier token `loc`.
    static bool tokenContains(const SourceLocation &loc, int file, int line,
                              int col);
    // Returns the nesting depth of the scope at `index`.
    int scopeDepth(int index) const;

    std::vector<Scope> mScopes;
    std::vector<Reference> mReferences;
    int mCurrentScope{-1};
    std::vector<Diagnostic> mDiagnostics;
    std::vector<std::string> mFileNames;
    int mLoopDepth{0};
    bool mValidateUses{false};
    bool mSocketsMod{false};
};
}
