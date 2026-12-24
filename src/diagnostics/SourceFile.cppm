module;
#include <filesystem>
#include <vector>
export module junopl.diagnostics.sourcefile;

export namespace JunoPL {
    struct SourceFile {
        std::filesystem::path path;
        std::vector<std::string> sourceLines;
    };
}