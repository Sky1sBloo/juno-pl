module;
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

export module junopl.lsp.symbols;

export import junopl.semantic;
export import junopl.diagnostics.sourcefile;
export import junopl.moduleloader;

export namespace JunoPL::Lsp {

/** 0-based LSP position using UTF-16 code unit columns. */
struct Position {
    int line = 0;
    int character = 0;
};

struct Range {
    Position start;
    Position end;
};

struct HoverResult {
    std::string markdown;
    Range range;
};

struct FeatureInput {
    std::string text;
    std::filesystem::path documentPath;
    int fileId = 0;
    int line = 0;
    int byteColumn = 0;
    bool socketsMod = false;
    const SemanticAnalyzer *analyzer = nullptr;
    const std::vector<SourceFile> *files = nullptr;
    const std::vector<ImportEdge> *imports = nullptr;
    const RootNode *root = nullptr;
};

/** LSP SymbolKind values used for Juno declarations. */
enum class SymbolKind : int {
    Function = 12,
    Variable = 13,
    Array = 18,
    Event = 24,
};

struct DocumentSymbolResult {
    std::string name;
    std::string detail;
    SymbolKind kind = SymbolKind::Variable;
    Range range;
    Range selectionRange;
    std::vector<DocumentSymbolResult> children;
};

struct FoldingRangeResult {
    int startLine = 0;
    int endLine = 0;
    std::string kind;
};

struct SignatureHelpParameter {
    std::string label;
    std::string documentation;
};

struct SignatureHelpSignature {
    std::string label;
    std::string documentation;
    std::string arities;
    std::vector<SignatureHelpParameter> parameters;
};

struct SignatureHelpResult {
    std::vector<SignatureHelpSignature> signatures;
    int activeSignature = 0;
    int activeParameter = 0;
    std::string arities;
};

struct DefinitionResult {
    std::filesystem::path path;
    Range range;
};

/**
Returns hover information for the identifier, standard-library call, or
keyword at `line`/`byteColumn`. The returned range uses UTF-16 columns.
*/
std::optional<HoverResult> hoverAt(const FeatureInput &input);

/**
Returns go-to-definition targets for the identifier or import string at
`line`/`byteColumn`. Symbol targets use the declaration location from the
semantic analyzer; import strings resolve to the imported file.
*/
std::vector<DefinitionResult> definitionAt(const FeatureInput &input);

/**
Returns signature help for the innermost call whose argument list contains
`line`/`byteColumn`. Qualified standard-library calls use the active operation
context (instruction after `do`, expression otherwise); unqualified calls
resolve user-defined callables through the semantic analyzer. Returns
std::nullopt outside a call or when the callee cannot be resolved.
*/
std::optional<SignatureHelpResult> signatureHelpAt(const FeatureInput &input);

/**
Returns a hierarchical outline of the declarations in the document at
`input.fileId`. Top-level `var`, `list`, `instr`, `expr`, `on`, and `receive`
declarations become symbols; local `var`/`list` declarations inside callable
and control-flow bodies become children of their enclosing callable. Ranges and
selection ranges use UTF-16 columns.
*/
std::vector<DocumentSymbolResult> documentSymbols(const FeatureInput &input);

/**
Returns folding ranges for declaration bodies, control-flow blocks, and
multi-line or consecutive comment groups in the document at `input.fileId`.
*/
std::vector<FoldingRangeResult> foldingRanges(const FeatureInput &input);

} // namespace JunoPL::Lsp
