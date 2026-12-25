module;
#include <expected>
#include <filesystem>
#include <string>
#include <vector>
export module junopl.filesystemsource;
export import junopl.sourceprovider;

export namespace JunoPL {
/**
SourceProvider backed by the real filesystem.
*/
class FileSystemSource : public SourceProvider {
  public:
    std::expected<std::string, SourceError>
    readText(const std::filesystem::path &path) const override;

    bool exists(const std::filesystem::path &path) const override;

    std::expected<std::vector<std::filesystem::path>, SourceError>
    list(const std::filesystem::path &path) const override;
};
}
