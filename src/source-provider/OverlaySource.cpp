module;
#include <algorithm>
#include <expected>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
module junopl.overlaysource;

import junopl.common.path;
import junopl.sourceprovider;

namespace JunoPL {
OverlaySource::OverlaySource(SourceProvider &base) : mBase(base) {}

std::string OverlaySource::keyFor(const std::filesystem::path &path) const {
    return normalizePath(path).string();
}

void OverlaySource::setText(const std::filesystem::path &path,
                            std::string text) {
    mOverlay.insert_or_assign(keyFor(path), std::move(text));
}

bool OverlaySource::removeText(const std::filesystem::path &path) {
    return mOverlay.erase(keyFor(path)) > 0;
}

bool OverlaySource::hasOverlay(const std::filesystem::path &path) const {
    return mOverlay.contains(keyFor(path));
}

std::expected<std::string, SourceError>
OverlaySource::readText(const std::filesystem::path &path) const {
    auto found = mOverlay.find(keyFor(path));
    if (found != mOverlay.end()) {
        return found->second;
    }
    return mBase.readText(path);
}

bool OverlaySource::exists(const std::filesystem::path &path) const {
    if (hasOverlay(path)) {
        return true;
    }
    return mBase.exists(path);
}

std::expected<std::vector<std::filesystem::path>, SourceError>
OverlaySource::list(const std::filesystem::path &path) const {
    const std::string dirKey = keyFor(path);
    auto baseEntries = mBase.list(path);
    if (!baseEntries.has_value() &&
        baseEntries.error().code != SourceErrorCode::NotFound) {
        return std::unexpected(baseEntries.error());
    }

    std::vector<std::filesystem::path> entries;
    std::unordered_set<std::string> seen;
    if (baseEntries.has_value()) {
        for (const auto &entry : *baseEntries) {
            entries.push_back(entry);
            seen.insert(keyFor(entry));
        }
    }

    for (const auto &[key, _] : mOverlay) {
        if (std::filesystem::path(key).parent_path().string() != dirKey) {
            continue;
        }
        if (seen.insert(key).second) {
            entries.push_back(std::filesystem::path(key));
        }
    }

    if (entries.empty() && !baseEntries.has_value()) {
        return std::unexpected(baseEntries.error());
    }

    std::sort(entries.begin(), entries.end());
    return entries;
}
}
