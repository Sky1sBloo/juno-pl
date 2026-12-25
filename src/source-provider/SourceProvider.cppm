module;
#include <expected>
#include <filesystem>
#include <string>
#include <vector>
export module junopl.sourceprovider;
export import junopl.sourceprovider.error;

export namespace JunoPL {
/**
Read-only access to source text addressed by path. Implementations decide
where the text comes from (the filesystem, open editor buffers, etc.), so
consumers such as the module loader and language server never touch files
directly.
*/
class SourceProvider {
  public:
    virtual ~SourceProvider() = default;

    /** Returns the full text of the source at `path`. */
    virtual std::expected<std::string, SourceError>
    readText(const std::filesystem::path &path) const = 0;

    /** True when a source exists at `path`; never throws on a broken path. */
    virtual bool exists(const std::filesystem::path &path) const = 0;

    /**
    Lists the direct entries of directory `path` (not recursive).
    */
    virtual std::expected<std::vector<std::filesystem::path>, SourceError>
    list(const std::filesystem::path &path) const = 0;
};
}