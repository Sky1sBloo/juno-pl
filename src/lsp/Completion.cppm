module;
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

export module junopl.lsp.completion;

import junopl.semantic;

export namespace JunoPL::Lsp {

/** Numeric values mirror LSP CompletionItemKind. */
enum class CompletionKind : int {
    Function = 3,
    Variable = 6,
    Module = 9,
    Keyword = 14,
    Snippet = 15,
    File = 17,
    Event = 23,
};

struct CompletionItem {
    std::string label;
    CompletionKind kind = CompletionKind::Keyword;
    std::string detail;
    std::string documentation;
    std::string insertText;
    std::string sortText;
    bool isSnippet = false;
    int replaceLine = 0;
    int replaceStartByte = 0;
    int replaceEndByte = 0;
};

struct CompletionInput {
    std::string text;
    std::filesystem::path documentPath;
    std::optional<std::filesystem::path> workspaceRoot;
    int line = 0;
    int byteColumn = 0;
    bool socketsMod = false;
    const SemanticAnalyzer *analyzer = nullptr;
    int fileId = 0;
};

/**
Builds completion items for `line`/`byteColumn` in `text`. Context is derived
from the token stream at the cursor, with the semantic analyzer supplying
visible symbols and custom declarations when available.
*/
std::vector<CompletionItem> complete(const CompletionInput &input);

} // namespace JunoPL::Lsp
