module;
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>
module junopl.filesystemsource;

import junopl.sourceprovider;

namespace JunoPL {
namespace {
std::string osErrorMessage() { return std::strerror(errno); }
} // namespace

std::expected<std::string, SourceError>
FileSystemSource::readText(const std::filesystem::path &path) const {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        std::error_code ec;
        const bool present = std::filesystem::exists(path, ec);
        const SourceErrorCode code = (ec || present)
                                         ? SourceErrorCode::NotReadable
                                         : SourceErrorCode::NotFound;
        return std::unexpected(SourceError{code, path, osErrorMessage()});
    }

    std::string text((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());
    if (in.bad()) {
        return std::unexpected(
            SourceError{SourceErrorCode::NotReadable, path, osErrorMessage()});
    }
    return text;
}

bool FileSystemSource::exists(const std::filesystem::path &path) const {
    std::error_code ec;
    return std::filesystem::exists(path, ec);
}

std::expected<std::vector<std::filesystem::path>, SourceError>
FileSystemSource::list(const std::filesystem::path &path) const {
    std::error_code ec;
    const bool present = std::filesystem::exists(path, ec);
    if (ec) {
        return std::unexpected(
            SourceError{SourceErrorCode::NotReadable, path, ec.message()});
    }
    if (!present) {
        return std::unexpected(
            SourceError{SourceErrorCode::NotFound, path, ""});
    }

    const bool directory = std::filesystem::is_directory(path, ec);
    if (ec) {
        return std::unexpected(
            SourceError{SourceErrorCode::NotReadable, path, ec.message()});
    }
    if (!directory) {
        return std::unexpected(
            SourceError{SourceErrorCode::NotDirectory, path, ""});
    }

    std::vector<std::filesystem::path> entries;
    std::filesystem::directory_iterator it(path, ec);
    if (ec) {
        return std::unexpected(
            SourceError{SourceErrorCode::NotReadable, path, ec.message()});
    }
    const std::filesystem::directory_iterator end;
    while (it != end) {
        entries.push_back(it->path());
        it.increment(ec);
        if (ec) {
            return std::unexpected(
                SourceError{SourceErrorCode::NotReadable, path, ec.message()});
        }
    }
    std::sort(entries.begin(), entries.end());
    return entries;
}

std::expected<void, SourceError>
FileSystemSource::writeText(const std::filesystem::path &path,
                            const std::string &data) {
    std::ofstream out(path);
    if (!out.is_open()) {
        return std::unexpected(SourceError{
            SourceErrorCode::NotWritable, path, osErrorMessage()});
    }
    out << data;
    if (!out.good()) {
        return std::unexpected(SourceError{
            SourceErrorCode::NotWritable, path, osErrorMessage()});
    }
    return {};
}
}
