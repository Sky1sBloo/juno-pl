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
    const SemanticAnalyzer *analyzer = nullptr;
    const std::vector<SourceFile> *files = nullptr;
    const std::vector<ImportEdge> *imports = nullptr;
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

} // namespace JunoPL::Lsp
