module;
#include <expected>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>
export module junopl.overlaysource;
export import junopl.sourceprovider;

export namespace JunoPL {
/**
SourceProvider that overlays open editor buffers on top of another provider.
Paths are normalized with junopl.common.path so overlay keys match the paths
the module loader resolves.
*/
class OverlaySource : public SourceProvider {
  public:
    explicit OverlaySource(SourceProvider &base);

    /** Adds or replaces the in-memory contents for `path`. */
    void setText(const std::filesystem::path &path, std::string text);

    /** Removes the overlay for `path`, falling back to the base provider. */
    bool removeText(const std::filesystem::path &path);

    /** True when `path` has an overlay entry. */
    bool hasOverlay(const std::filesystem::path &path) const;

    std::expected<std::string, SourceError>
    readText(const std::filesystem::path &path) const override;

    bool exists(const std::filesystem::path &path) const override;

    std::expected<std::vector<std::filesystem::path>, SourceError>
    list(const std::filesystem::path &path) const override;

  private:
    std::string keyFor(const std::filesystem::path &path) const;

    SourceProvider &mBase;
    std::unordered_map<std::string, std::string> mOverlay;
};
}
