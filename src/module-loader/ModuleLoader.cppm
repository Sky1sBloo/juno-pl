module;
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
export module junopl.moduleloader;

export import junopl.common.location;
export import junopl.diagnostics.sourcefile;
export import junopl.diagnostics.diagnostic;
export import junopl.parser.nodes;
export import junopl.sourceprovider;

export namespace JunoPL {
/**
A resolved import statement: which file contains the import, where it appears,
and which file-table entry its target resolved to. Kept separately from the
merged AST because RootNode::merge() drops ImportNodes.
 */
struct ImportEdge {
    int fromFileId = -1;
    SourceLocation loc;
    int targetFileId = -1;
    std::string path;
};

/**
Loads an entry module and everything it imports into a single AST.

Each module is parsed exactly once and spliced into one root, post-order and
include-once: imports are resolved depth-first so a module's declarations
land after everything it imports (top-level `var`/`list` initializers execute
in body order), a module already processed is skipped, and an import found in
`mChain` is a cycle. ImportNode entries never survive into the returned root,
so no import reaches the semantic analyzer.

Load errors do not abort the load: diagnostics are collected and any AST
produced by the remaining modules is kept. A module that fails to parse still
contributes whatever partial AST the parser produced.
 */
class ModuleLoader {
  public:
    struct Result {
        std::unique_ptr<RootNode> root;
        // Indexed by Diagnostic::fileId (files[0] is the entry module).
        std::vector<SourceFile> files;
        std::vector<Diagnostic> diagnostics;
        // One edge per import occurrence, including missing/cyclic targets.
        std::vector<ImportEdge> imports;
    };

  public:
    explicit ModuleLoader(SourceProvider &sources);

    /**
    Loads `entry` and its transitive imports. Diagnostics are returned in
    Result::diagnostics; Result::root is null only when no AST could be
    produced for the entry module.
     */
    Result load(const std::filesystem::path &entry);

  private:
    void processModule(const std::filesystem::path &canonicalPath);

    /** Returns the FileId for a module, registering it in the file table. */
    int fileIdFor(const std::filesystem::path &canonicalPath);
    void addFileError(int fileId, const std::filesystem::path &path,
                      const SourceError &error);

    SourceProvider &mSources;
    Result mResult;
    std::unordered_map<std::string, int> mFileIds; // canonical path -> FileId
    std::unordered_set<std::string> mProcessed;
    std::vector<std::filesystem::path> mChain; // modules in progress
};
} // namespace JunoPL
