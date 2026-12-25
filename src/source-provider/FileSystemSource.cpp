module;
#include <expected>
#include <filesystem>
#include <vector>
module junopl.sourceprovider.filesystemsource;

namespace JunoPL {
std::expected<std::string, SourceError>
FileSystemSource::readText(const std::filesystem::path &path) const {}

bool FileSystemSource::exists(const std::filesystem::path &path) const {}

std::expected<std::vector<std::filesystem::path>, SourceError>
FileSystemSource::list(const std::filesystem::path &path) const {}
}