module;
#include <filesystem>
#include <vector>
#include <string>
export module junopl.diagnostics.sourcefile;

export namespace JunoPL {
    using SourceLines = std::vector<std::string>;

    struct SourceFile {
        std::filesystem::path path;
        SourceLines sourceLines;
    };
}